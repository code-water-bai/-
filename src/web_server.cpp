#include "web_server.h"

#include "auth_manager.h"
#include "input_utils.h"
#include "resident_manager.h"

#include "../third_party/httplib.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <vector>

#ifdef _WIN32
#include <shellapi.h>
#include <windows.h>
#endif

using namespace std;

namespace {
// 把普通文本转换成合法 JSON 字符串，重点处理引号、反斜杠和换行。
string jsonText(const string& text) {
    ostringstream output; // JSON 转义结果
    output << '"';
    for (const unsigned char ch : text) {
        switch (ch) {
        case '"':
            output << "\\\"";
            break;
        case '\\':
            output << "\\\\";
            break;
        case '\n':
            output << "\\n";
            break;
        case '\r':
            output << "\\r";
            break;
        case '\t':
            output << "\\t";
            break;
        default:
            if (ch < 0x20) {
                output << "\\u" << hex << setw(4) << setfill('0') << static_cast<int>(ch) << dec;
            } else {
                output << static_cast<char>(ch);
            }
            break;
        }
    }
    output << '"';
    return output.str();
}

// 输出固定两位小数的 JSON 数字。
string jsonNumber(double value) {
    ostringstream output; // JSON 数字文本
    output << fixed << setprecision(2) << value;
    return output.str();
}

// 获取当前时间，格式 YYYY-MM-DD HH:MM:SS，用于工单流程时间线。
string currentDateTimeText() {
    const time_t now = time(nullptr);
    struct tm timeInfo {};
#ifdef _WIN32
    localtime_s(&timeInfo, &now);
#else
    localtime_r(&now, &timeInfo);
#endif
    char buffer[24] = {};
    snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d:%02d",
             timeInfo.tm_year + 1900, timeInfo.tm_mon + 1, timeInfo.tm_mday,
             timeInfo.tm_hour, timeInfo.tm_min, timeInfo.tm_sec);
    return string(buffer);
}

// 设置统一的 JSON 响应格式。
void sendJson(httplib::Response& response, const string& body, int status = 200) {
    response.status = status;
    response.set_header("Cache-Control", "no-store");
    response.set_content(body, "application/json; charset=UTF-8");
}

// 返回简单错误对象。
void sendError(httplib::Response& response, const string& message, int status = 400) {
    sendJson(response, "{\"ok\":false,\"message\":" + jsonText(message) + "}", status);
}

// 把文本转换成小写，便于英文编号和字母搜索时忽略大小写。
string lowerAscii(string text) {
    for (char& ch : text) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return text;
}

// 查找可修改住户。
Resident* findResidentMutable(DataStore& store, const string& residentId) {
    for (Resident& resident : store.residents) {
        if (resident.residentId == residentId) {
            return &resident;
        }
    }
    return nullptr;
}

// 查找只读住户。
const Resident* findResident(const DataStore& store, const string& residentId) {
    for (const Resident& resident : store.residents) {
        if (resident.residentId == residentId) {
            return &resident;
        }
    }
    return nullptr;
}

// 查找房型。
const RoomType* findRoomType(const DataStore& store, const string& roomTypeId) {
    for (const RoomType& roomType : store.roomTypes) {
        if (roomType.roomTypeId == roomTypeId) {
            return &roomType;
        }
    }
    return nullptr;
}

// 查找收费项目。
const FeeItem* findFeeItem(const DataStore& store, const string& feeId) {
    for (const FeeItem& item : store.feeItems) {
        if (item.feeId == feeId) {
            return &item;
        }
    }
    return nullptr;
}

// 查找待缴账单。
Bill* findBillMutable(DataStore& store, const string& billId) {
    for (Bill& bill : store.bills) {
        if (bill.billId == billId) {
            return &bill;
        }
    }
    return nullptr;
}

// 查找车位。
ParkingSpace* findParkingMutable(DataStore& store, const string& parkingId) {
    for (ParkingSpace& space : store.parkingSpaces) {
        if (space.parkingId == parkingId) {
            return &space;
        }
    }
    return nullptr;
}

// 查找某住户已经使用的车位。
const ParkingSpace* findParkingByResident(const DataStore& store, const string& residentId) {
    for (const ParkingSpace& space : store.parkingSpaces) {
        if (!residentId.empty() && space.residentId == residentId) {
            return &space;
        }
    }
    return nullptr;
}

// 根据前缀生成下一个三位编号。
string nextNumberedId(const vector<string>& ids, const string& prefix) {
    int maximum = 0; // 当前最大序号
    for (const string& id : ids) {
        if (id.size() > prefix.size() && id.rfind(prefix, 0) == 0) {
            try {
                maximum = max(maximum, stoi(id.substr(prefix.size())));
            } catch (const exception&) {
                // 异常编号忽略，不影响其他记录。
            }
        }
    }
    ostringstream output; // 新编号
    output << prefix << setw(3) << setfill('0') << maximum + 1;
    return output.str();
}

// 生成下一个整数工单编号。
int nextIntegerId(const vector<int>& ids) {
    return ids.empty() ? 1 : *max_element(ids.begin(), ids.end()) + 1;
}

// 判断字符串是否包含查询关键字，英文不区分大小写。
bool containsKeyword(const string& text, const string& keyword) {
    if (keyword.empty()) {
        return true;
    }
    return lowerAscii(text).find(lowerAscii(keyword)) != string::npos;
}

// 返回报修/投诉状态排序优先级：未完成靠前，已完成靠后。
// 同时兼容旧三级状态与新五级报修状态。
// 参数 status：工单当前状态。
// 返回值：数值越小，越靠前显示。
int workOrderStatusPriority(const string& status) {
    if (status == "待处理" || status == "已受理待派单" || status == "已受理待跟进") {
        return 0;
    }
    if (status == "处理中" || status == "已派单师傅上门中" || status == "现场维修处理中" ||
        status == "已分派专人核实" || status == "核实中待反馈") {
        return 1;
    }
    if (status == "维修完成待确认" || status == "处理完成待确认") {
        return 2;
    }
    if (status == "已完成" || status == "已结案") {
        return 3;
    }
    return 4;
}

// 把 URL 参数转换为整数；失败时返回默认值。
int intParam(const httplib::Request& request, const string& name, int defaultValue = 0) {
    if (!request.has_param(name)) {
        return defaultValue;
    }
    try {
        return stoi(request.get_param_value(name));
    } catch (const exception&) {
        return defaultValue;
    }
}

// 把 URL 参数转换为浮点数；失败时返回默认值。
double doubleParam(const httplib::Request& request, const string& name, double defaultValue = 0.0) {
    if (!request.has_param(name)) {
        return defaultValue;
    }
    try {
        return stod(request.get_param_value(name));
    } catch (const exception&) {
        return defaultValue;
    }
}

// 返回参数文本，不存在时返回空字符串。
string textParam(const httplib::Request& request, const string& name) {
    return request.has_param(name) ? trim(request.get_param_value(name)) : "";
}
} // namespace

// 可视化服务的具体实现类。
class PropertyWebApplication {
public:
    PropertyWebApplication(DataStore& store, string webRoot)
        : store_(store), auth_(store), webRoot_(std::move(webRoot)) {
    }

    // 注册路由并阻塞运行服务。
    int start(int preferredPort, bool openBrowser) {
        registerRoutes();

        if (!server_.set_mount_point("/", webRoot_)) {
            cerr << "无法加载前端目录：" << webRoot_ << '\n';
            return 1;
        }

        int actualPort = 0; // 最终成功绑定的端口
        for (int port = preferredPort; port < preferredPort + 30; ++port) {
            if (server_.bind_to_port("127.0.0.1", port)) {
                actualPort = port;
                break;
            }
        }
        if (actualPort == 0) {
            cerr << "无法在 " << preferredPort << "-" << preferredPort + 29 << " 范围内找到可用端口。\n";
            return 1;
        }

        const string url = "http://127.0.0.1:" + to_string(actualPort);
        cout << "可视化服务已启动：" << url << '\n';
        cout << "关闭此控制台窗口即可停止服务。\n";
#ifdef _WIN32
        if (openBrowser) {
            ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
#endif

        if (!server_.listen_after_bind()) {
            cerr << "Web 服务运行失败。\n";
            return 1;
        }
        return 0;
    }

private:
    DataStore& store_;       // 共享数据仓库
    AuthManager auth_;       // 登录状态
    string webRoot_;         // 前端静态文件目录
    httplib::Server server_; // 本地 HTTP 服务

    bool isLoggedIn() const {
        return auth_.currentAccount() != nullptr;
    }

    bool isAdmin() const {
        const Account* account = auth_.currentAccount(); // 当前账号
        return account != nullptr && account->role == UserRole::Admin;
    }

    string currentResidentId() const {
        const Account* account = auth_.currentAccount(); // 当前账号
        return account == nullptr ? "" : account->residentId;
    }

    bool requireLogin(httplib::Response& response) const {
        if (!isLoggedIn()) {
            sendError(response, "请先登录", 401);
            return false;
        }
        return true;
    }

    bool requireAdmin(httplib::Response& response) const {
        if (!isLoggedIn()) {
            sendError(response, "请先登录", 401);
            return false;
        }
        if (!isAdmin()) {
            sendError(response, "当前账号没有管理员权限", 403);
            return false;
        }
        return true;
    }

    string sessionJson() const {
        const Account* account = auth_.currentAccount(); // 当前账号
        if (account == nullptr) {
            return "{\"ok\":true,\"loggedIn\":false}";
        }
        return "{\"ok\":true,\"loggedIn\":true,\"loginName\":" + jsonText(account->loginName) +
               ",\"role\":" + jsonText(userRoleToString(account->role)) +
               ",\"residentId\":" + jsonText(account->residentId) + "}";
    }

    string communityJson() const {
        return "{\"name\":" + jsonText(store_.community.name) +
               ",\"buildingCount\":" + to_string(store_.community.buildingCount) +
               ",\"address\":" + jsonText(store_.community.address) +
               ",\"totalArea\":" + jsonNumber(store_.community.totalArea) + "}";
    }

    string roomTypeJson(const RoomType& roomType) const {
        int residentCount = 0; // 该房型的住户数量
        for (const Resident& resident : store_.residents) {
            if (resident.roomTypeId == roomType.roomTypeId) {
                ++residentCount;
            }
        }
        return "{\"roomTypeId\":" + jsonText(roomType.roomTypeId) +
               ",\"typeName\":" + jsonText(roomType.typeName) +
               ",\"buildingArea\":" + jsonNumber(roomType.buildingArea) +
               ",\"residentCount\":" + to_string(residentCount) + "}";
    }

    string residentJson(const Resident& resident) const {
        const RoomType* roomType = findRoomType(store_, resident.roomTypeId); // 对应房型
        const ResidentOverview overview = buildResidentOverview(store_, resident.residentId); // 关联概况
        return "{\"residentId\":" + jsonText(resident.residentId) +
               ",\"name\":" + jsonText(resident.name) +
               ",\"phone\":" + jsonText(resident.phone) +
               ",\"address\":" + jsonText(resident.address) +
               ",\"roomTypeId\":" + jsonText(resident.roomTypeId) +
               ",\"roomTypeName\":" + jsonText(roomType == nullptr ? "" : roomType->typeName) +
               ",\"prepaidAmount\":" + jsonNumber(resident.prepaidAmount) +
               ",\"arrearsAmount\":" + jsonNumber(resident.arrearsAmount) +
               ",\"parkingId\":" + jsonText(overview.parkingId) +
               ",\"parkingLocation\":" + jsonText(overview.parkingLocation) +
               ",\"parkingMonthlyFee\":" + jsonNumber(overview.parkingMonthlyFee) +
               ",\"pendingBills\":" + to_string(overview.pendingBills) +
               ",\"pendingBillAmount\":" + jsonNumber(overview.pendingBillAmount) +
               ",\"repairCount\":" + to_string(overview.repairs) +
               ",\"openRepairs\":" + to_string(overview.openRepairs) +
               ",\"complaintCount\":" + to_string(overview.complaints) +
               ",\"openComplaints\":" + to_string(overview.openComplaints) + "}";
    }

    string parkingJson(const ParkingSpace& space) const {
        const Resident* resident = findResident(store_, space.residentId); // 车位所属住户
        return "{\"parkingId\":" + jsonText(space.parkingId) +
               ",\"residentId\":" + jsonText(space.residentId) +
               ",\"residentName\":" + jsonText(resident == nullptr ? "" : resident->name) +
               ",\"location\":" + jsonText(space.location) +
               ",\"monthlyFee\":" + jsonNumber(space.monthlyFee) + "}";
    }

    string feeJson(const FeeItem& item) const {
        return "{\"feeId\":" + jsonText(item.feeId) +
               ",\"name\":" + jsonText(item.name) +
               ",\"amount\":" + jsonNumber(item.amount) +
               ",\"unit\":" + jsonText(item.unit) +
               ",\"cycle\":" + jsonText(item.cycle) + "}";
    }

    string billJson(const Bill& bill) const {
        const Resident* resident = findResident(store_, bill.residentId); // 账单所属住户
        return "{\"billId\":" + jsonText(bill.billId) +
               ",\"residentId\":" + jsonText(bill.residentId) +
               ",\"residentName\":" + jsonText(resident == nullptr ? "未知住户" : resident->name) +
               ",\"feeItemId\":" + jsonText(bill.feeItemId) +
               ",\"feeName\":" + jsonText(bill.feeName) +
               ",\"amount\":" + jsonNumber(bill.amount) +
               ",\"generateDate\":" + jsonText(bill.generateDate) +
               ",\"status\":" + jsonText(bill.status) +
               ",\"payDate\":" + jsonText(bill.payDate) + "}";
    }

    string repairJson(const RepairRecord& record) const {
        const Resident* resident = findResident(store_, record.residentId); // 报修住户
        return "{\"repairId\":" + to_string(record.repairId) +
               ",\"residentId\":" + jsonText(record.residentId) +
               ",\"residentName\":" + jsonText(resident == nullptr ? "未知住户" : resident->name) +
               ",\"submitDate\":" + jsonText(record.submitDate) +
               ",\"description\":" + jsonText(record.description) +
               ",\"status\":" + jsonText(record.status) +
               ",\"reply\":" + jsonText(record.reply) +
               ",\"acceptTime\":" + jsonText(record.acceptTime) +
               ",\"assignTime\":" + jsonText(record.assignTime) +
               ",\"onSiteTime\":" + jsonText(record.onSiteTime) +
               ",\"finishTime\":" + jsonText(record.finishTime) +
               ",\"closeTime\":" + jsonText(record.closeTime) + "}";
    }

    string complaintJson(const ComplaintRecord& record) const {
        const Resident* resident = findResident(store_, record.residentId); // 投诉住户
        return "{\"complaintId\":" + to_string(record.complaintId) +
               ",\"residentId\":" + jsonText(record.residentId) +
               ",\"residentName\":" + jsonText(resident == nullptr ? "未知住户" : resident->name) +
               ",\"submitDate\":" + jsonText(record.submitDate) +
               ",\"description\":" + jsonText(record.description) +
               ",\"status\":" + jsonText(record.status) +
               ",\"reply\":" + jsonText(record.reply) +
               ",\"acceptTime\":" + jsonText(record.acceptTime) +
               ",\"assignTime\":" + jsonText(record.assignTime) +
               ",\"verifyTime\":" + jsonText(record.verifyTime) +
               ",\"resolveTime\":" + jsonText(record.resolveTime) +
               ",\"closeTime\":" + jsonText(record.closeTime) + "}";
    }

    void registerRoutes() {        server_.Get("/api/health", [](const httplib::Request&, httplib::Response& response) {
            sendJson(response, "{\"ok\":true,\"service\":\"property-management\"}");
        });

        server_.Post("/api/login", [this](const httplib::Request& request, httplib::Response& response) {
            const string loginName = textParam(request, "loginName"); // 登录账号
            const string password = textParam(request, "password");   // 登录密码
            auth_.logout();
            if (auth_.login(loginName, password)) {
                sendJson(response, sessionJson());
            } else {
                sendError(response, "账号或密码错误", 401);
            }
        });

        server_.Post("/api/logout", [this](const httplib::Request&, httplib::Response& response) {
            auth_.logout();
            sendJson(response, "{\"ok\":true}");
        });

        server_.Get("/api/session", [this](const httplib::Request&, httplib::Response& response) {
            sendJson(response, sessionJson());
        });

        // 注册页不需要登录，因此单独提供公开的房型选项接口。
        server_.Get("/api/register/options", [this](const httplib::Request&, httplib::Response& response) {
            ostringstream json; // 注册页房型选项
            json << "{\"ok\":true,\"roomTypes\":[";
            for (size_t index = 0; index < store_.roomTypes.size(); ++index) {
                if (index > 0) {
                    json << ',';
                }
                json << roomTypeJson(store_.roomTypes[index]);
            }
            json << "]}";
            sendJson(response, json.str());
        });

        // 新住户自主注册：创建住户资料和登录账号，并自动登录。
        server_.Post("/api/register", [this](const httplib::Request& request, httplib::Response& response) {
            const string name = textParam(request, "name");               // 住户姓名
            const string phone = textParam(request, "phone");             // 联系电话
            const string address = textParam(request, "address");         // 联系地址
            const string roomTypeId = textParam(request, "roomTypeId");   // 房型编号
            const string password = textParam(request, "password");       // 登录密码
            const string confirmPassword = textParam(request, "confirmPassword"); // 确认密码

            if (name.empty() || phone.empty() || address.empty()) {
                sendError(response, "姓名、电话和地址不能为空");
                return;
            }
            if (findRoomType(store_, roomTypeId) == nullptr) {
                sendError(response, "请选择有效的房型");
                return;
            }
            if (password.size() < 6) {
                sendError(response, "密码长度不能少于 6 位");
                return;
            }
            if (password != confirmPassword) {
                sendError(response, "两次输入的密码不一致");
                return;
            }
            for (const Resident& resident : store_.residents) {
                if (resident.phone == phone) {
                    sendError(response, "该手机号已经注册");
                    return;
                }
            }

            vector<string> ids; // 现有住户编号
            for (const Resident& resident : store_.residents) {
                ids.push_back(resident.residentId);
            }

            Resident resident; // 新注册住户
            resident.residentId = nextNumberedId(ids, "R");
            resident.name = name;
            resident.phone = phone;
            resident.address = address;
            resident.roomTypeId = roomTypeId;
            resident.prepaidAmount = 0.0;
            resident.arrearsAmount = 0.0;

            store_.residents.push_back(resident);
            store_.accounts.push_back({resident.residentId, password, UserRole::Resident, resident.residentId});
            store_.saveAllData();

            auth_.logout();
            auth_.login(resident.residentId, password);
            sendJson(response, "{\"ok\":true,\"message\":\"注册成功\",\"residentId\":" +
                                   jsonText(resident.residentId) + ",\"session\":" + sessionJson() + "}");
        });

        // 当前登录账号修改自己的密码。
        server_.Post("/api/change-password", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            const string oldPassword = textParam(request, "oldPassword");         // 旧密码
            const string newPassword = textParam(request, "newPassword");         // 新密码
            const string confirmPassword = textParam(request, "confirmPassword"); // 确认新密码

            if (newPassword.size() < 6) {
                sendError(response, "新密码长度不能少于 6 位");
                return;
            }
            if (newPassword != confirmPassword) {
                sendError(response, "两次输入的新密码不一致");
                return;
            }
            if (newPassword == oldPassword) {
                sendError(response, "新密码不能与旧密码相同");
                return;
            }
            if (!auth_.changePassword(oldPassword, newPassword)) {
                sendError(response, "旧密码错误", 403);
                return;
            }
            sendJson(response, "{\"ok\":true,\"message\":\"密码修改成功\"}");
        });

        server_.Get("/api/dashboard", [this](const httplib::Request&, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }

            double totalPrepaid = 0.0; // 预付款合计
            double totalArrears = 0.0; // 欠费合计
            int arrearsResidents = 0;  // 欠费住户数
            for (const Resident& resident : store_.residents) {
                totalPrepaid += resident.prepaidAmount;
                totalArrears += resident.arrearsAmount;
                if (resident.arrearsAmount > 0) {
                    ++arrearsResidents;
                }
            }

            int occupiedParking = 0; // 已分配车位
            for (const ParkingSpace& space : store_.parkingSpaces) {
                if (!space.residentId.empty()) {
                    ++occupiedParking;
                }
            }

            int openRepairs = 0; // 未完成报修
            for (const RepairRecord& record : store_.repairs) {
                if (record.status != "已完成") {
                    ++openRepairs;
                }
            }
            int openComplaints = 0; // 未完成投诉
            for (const ComplaintRecord& record : store_.complaints) {
                if (record.status != "已完成") {
                    ++openComplaints;
                }
            }

            int pendingBills = 0;            // 待缴账单数量
            double pendingBillAmount = 0.0;  // 待缴账单金额
            for (const Bill& bill : store_.bills) {
                if (bill.status == "待缴费") {
                    ++pendingBills;
                    pendingBillAmount += bill.amount;
                }
            }

            vector<const Resident*> arrearsList; // 欠费住户指针列表
            for (const Resident& resident : store_.residents) {
                if (resident.arrearsAmount > 0) {
                    arrearsList.push_back(&resident);
                }
            }
            sort(arrearsList.begin(), arrearsList.end(), [](const Resident* left, const Resident* right) {
                return left->arrearsAmount > right->arrearsAmount;
            });

            ostringstream json; // 仪表盘 JSON
            json << "{\"ok\":true,\"session\":" << sessionJson()
                 << ",\"community\":" << communityJson()
                 << ",\"stats\":{\"residents\":" << store_.residents.size()
                 << ",\"accounts\":" << store_.accounts.size()
                 << ",\"roomTypes\":" << store_.roomTypes.size()
                 << ",\"parkingTotal\":" << store_.parkingSpaces.size()
                 << ",\"parkingOccupied\":" << occupiedParking
                 << ",\"totalPrepaid\":" << jsonNumber(totalPrepaid)
                 << ",\"totalArrears\":" << jsonNumber(totalArrears)
                 << ",\"arrearsResidents\":" << arrearsResidents
                 << ",\"repairs\":" << store_.repairs.size()
                 << ",\"complaints\":" << store_.complaints.size()
                 << ",\"openRepairs\":" << openRepairs
                 << ",\"openComplaints\":" << openComplaints
                 << ",\"pendingBills\":" << pendingBills
                 << ",\"pendingBillAmount\":" << jsonNumber(pendingBillAmount) << "}"
                 << ",\"roomTypes\":["; // 房型可视化数据
            for (size_t index = 0; index < store_.roomTypes.size(); ++index) {
                if (index > 0) {
                    json << ',';
                }
                json << roomTypeJson(store_.roomTypes[index]);
            }
            json << "],\"arrears\":["; // 欠费排行
            const size_t topCount = min<size_t>(10, arrearsList.size());
            for (size_t index = 0; index < topCount; ++index) {
                if (index > 0) {
                    json << ',';
                }
                const Resident& resident = *arrearsList[index]; // 当前住户
                json << "{\"residentId\":" << jsonText(resident.residentId)
                     << ",\"name\":" << jsonText(resident.name)
                     << ",\"address\":" << jsonText(resident.address)
                     << ",\"arrearsAmount\":" << jsonNumber(resident.arrearsAmount) << '}';
            }
            json << "]}";
            sendJson(response, json.str());
        });

        server_.Get("/api/community", [this](const httplib::Request&, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            sendJson(response, "{\"ok\":true,\"community\":" + communityJson() + "}");
        });

        server_.Post("/api/community/update", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireAdmin(response)) {
                return;
            }
            store_.community.name = textParam(request, "name");
            store_.community.buildingCount = intParam(request, "buildingCount", store_.community.buildingCount);
            store_.community.address = textParam(request, "address");
            store_.community.totalArea = doubleParam(request, "totalArea", store_.community.totalArea);
            if (store_.community.name.empty() || store_.community.address.empty()) {
                sendError(response, "小区名称和地址不能为空");
                return;
            }
            store_.saveAllData();
            sendJson(response, "{\"ok\":true,\"community\":" + communityJson() + "}");
        });

        server_.Get("/api/roomtypes", [this](const httplib::Request&, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            ostringstream json; // 房型列表
            json << "{\"ok\":true,\"items\":[";
            for (size_t index = 0; index < store_.roomTypes.size(); ++index) {
                if (index > 0) {
                    json << ',';
                }
                json << roomTypeJson(store_.roomTypes[index]);
            }
            json << "]}";
            sendJson(response, json.str());
        });

        server_.Post("/api/roomtypes/add", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireAdmin(response)) {
                return;
            }
            RoomType roomType; // 新房间类型
            vector<string> ids; // 现有房型编号
            for (const RoomType& item : store_.roomTypes) {
                ids.push_back(item.roomTypeId);
            }
            roomType.roomTypeId = nextNumberedId(ids, "T");
            roomType.typeName = textParam(request, "typeName");
            roomType.buildingArea = doubleParam(request, "buildingArea", 0.0);
            if (roomType.typeName.empty() || roomType.buildingArea <= 0) {
                sendError(response, "房型名称和建筑面积必须有效");
                return;
            }
            store_.roomTypes.push_back(roomType);
            store_.saveAllData();
            sendJson(response, "{\"ok\":true,\"item\":" + roomTypeJson(roomType) + "}");
        });

        server_.Post("/api/roomtypes/update", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireAdmin(response)) {
                return;
            }
            const string roomTypeId = textParam(request, "roomTypeId"); // 目标房型
            for (RoomType& roomType : store_.roomTypes) {
                if (roomType.roomTypeId == roomTypeId) {
                    roomType.typeName = textParam(request, "typeName");
                    roomType.buildingArea = doubleParam(request, "buildingArea", roomType.buildingArea);
                    if (roomType.typeName.empty() || roomType.buildingArea <= 0) {
                        sendError(response, "房型名称和建筑面积必须有效");
                        return;
                    }
                    store_.saveAllData();
                    sendJson(response, "{\"ok\":true,\"item\":" + roomTypeJson(roomType) + "}");
                    return;
                }
            }
            sendError(response, "未找到房型", 404);
        });

        server_.Post("/api/roomtypes/delete", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireAdmin(response)) {
                return;
            }
            const string roomTypeId = textParam(request, "roomTypeId"); // 目标房型
            for (const Resident& resident : store_.residents) {
                if (resident.roomTypeId == roomTypeId) {
                    sendError(response, "该房型仍被住户使用，不能删除");
                    return;
                }
            }
            const size_t oldSize = store_.roomTypes.size(); // 删除前数量
            store_.roomTypes.erase(remove_if(store_.roomTypes.begin(), store_.roomTypes.end(),
                                             [&roomTypeId](const RoomType& item) {
                                                 return item.roomTypeId == roomTypeId;
                                             }),
                                   store_.roomTypes.end());
            if (store_.roomTypes.size() == oldSize) {
                sendError(response, "未找到房型", 404);
                return;
            }
            store_.saveAllData();
            sendJson(response, "{\"ok\":true}");
        });        server_.Get("/api/residents", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            const string keyword = textParam(request, "query"); // 搜索关键字
            const bool admin = isAdmin();                     // 是否管理员
            const string ownId = currentResidentId();         // 当前住户编号

            ostringstream json; // 住户列表
            json << "{\"ok\":true,\"items\":[";
            bool first = true; // 是否第一条记录
            for (const Resident& resident : store_.residents) {
                if (!admin && resident.residentId != ownId) {
                    continue;
                }
                if (!containsKeyword(resident.residentId, keyword) &&
                    !containsKeyword(resident.name, keyword) &&
                    !containsKeyword(resident.phone, keyword) &&
                    !containsKeyword(resident.address, keyword)) {
                    continue;
                }
                if (!first) {
                    json << ',';
                }
                first = false;
                json << residentJson(resident);
            }
            json << "]}";
            sendJson(response, json.str());
        });

        server_.Post("/api/residents/update", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            const string residentId = textParam(request, "residentId"); // 目标住户
            if (!isAdmin() && residentId != currentResidentId()) {
                sendError(response, "只能修改自己的资料", 403);
                return;
            }
            Resident* resident = findResidentMutable(store_, residentId); // 目标住户指针
            if (resident == nullptr) {
                sendError(response, "未找到住户", 404);
                return;
            }
            if (request.has_param("name")) {
                resident->name = textParam(request, "name");
            }
            if (request.has_param("phone")) {
                resident->phone = textParam(request, "phone");
            }
            if (request.has_param("address")) {
                resident->address = textParam(request, "address");
            }
            if (isAdmin() && request.has_param("prepaidAmount")) {
                resident->prepaidAmount = doubleParam(request, "prepaidAmount", resident->prepaidAmount);
            }
            if (isAdmin() && request.has_param("arrearsAmount")) {
                resident->arrearsAmount = doubleParam(request, "arrearsAmount", resident->arrearsAmount);
            }
            if (resident->name.empty() || resident->phone.empty() || resident->address.empty()) {
                sendError(response, "姓名、电话和地址不能为空");
                return;
            }
            store_.saveAllData();
            sendJson(response, "{\"ok\":true,\"item\":" + residentJson(*resident) + "}");
        });

        server_.Post("/api/residents/add", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireAdmin(response)) {
                return;
            }
            const string roomTypeId = textParam(request, "roomTypeId"); // 新房型
            if (findRoomType(store_, roomTypeId) == nullptr) {
                sendError(response, "房型编号不存在");
                return;
            }

            vector<string> ids; // 现有住户编号
            for (const Resident& resident : store_.residents) {
                ids.push_back(resident.residentId);
            }

            Resident resident; // 新住户
            resident.residentId = nextNumberedId(ids, "R");
            resident.name = textParam(request, "name");
            resident.phone = textParam(request, "phone");
            resident.address = textParam(request, "address");
            resident.roomTypeId = roomTypeId;
            resident.prepaidAmount = doubleParam(request, "prepaidAmount", 0.0);
            resident.arrearsAmount = doubleParam(request, "arrearsAmount", 0.0);
            if (resident.name.empty() || resident.phone.empty() || resident.address.empty()) {
                sendError(response, "姓名、电话和地址不能为空");
                return;
            }
            string password = textParam(request, "password"); // 初始密码
            if (password.empty()) {
                password = "123456";
            }
            store_.residents.push_back(resident);
            store_.accounts.push_back({resident.residentId, password, UserRole::Resident, resident.residentId});
            store_.saveAllData();
            sendJson(response, "{\"ok\":true,\"item\":" + residentJson(resident) + "}");
        });

        server_.Post("/api/residents/delete", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireAdmin(response)) {
                return;
            }
            const string residentId = textParam(request, "residentId"); // 目标住户
            for (ParkingSpace& space : store_.parkingSpaces) {
                if (space.residentId == residentId) {
                    space.residentId.clear();
                }
            }
            store_.accounts.erase(remove_if(store_.accounts.begin(), store_.accounts.end(),
                                            [&residentId](const Account& account) {
                                                return account.role == UserRole::Resident &&
                                                       account.residentId == residentId;
                                            }),
                                  store_.accounts.end());
            store_.repairs.erase(remove_if(store_.repairs.begin(), store_.repairs.end(),
                                           [&residentId](const RepairRecord& item) {
                                               return item.residentId == residentId;
                                           }),
                                 store_.repairs.end());
            store_.complaints.erase(remove_if(store_.complaints.begin(), store_.complaints.end(),
                                              [&residentId](const ComplaintRecord& item) {
                                                  return item.residentId == residentId;
                                              }),
                                    store_.complaints.end());
            const size_t oldSize = store_.residents.size(); // 删除前住户数
            store_.residents.erase(remove_if(store_.residents.begin(), store_.residents.end(),
                                             [&residentId](const Resident& item) {
                                                 return item.residentId == residentId;
                                             }),
                                   store_.residents.end());
            if (store_.residents.size() == oldSize) {
                sendError(response, "未找到住户", 404);
                return;
            }
            store_.saveAllData();
            sendJson(response, "{\"ok\":true}");
        });

        server_.Get("/api/parking", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            string residentId = textParam(request, "residentId"); // 查询住户
            if (!isAdmin()) {
                residentId = currentResidentId();
            }
            ostringstream json; // 车位列表
            json << "{\"ok\":true,\"items\":[";
            bool first = true; // 是否第一条
            for (const ParkingSpace& space : store_.parkingSpaces) {
                if (!residentId.empty() && space.residentId != residentId) {
                    continue;
                }
                if (!first) {
                    json << ',';
                }
                first = false;
                json << parkingJson(space);
            }
            json << "]}";
            sendJson(response, json.str());
        });

        server_.Post("/api/parking/assign", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireAdmin(response)) {
                return;
            }
            const string parkingId = textParam(request, "parkingId"); // 目标车位
            string residentId = textParam(request, "residentId");     // 新住户
            ParkingSpace* space = findParkingMutable(store_, parkingId); // 目标车位
            if (space == nullptr) {
                sendError(response, "未找到车位", 404);
                return;
            }
            if (residentId == "-") {
                residentId.clear();
            }
            if (!residentId.empty()) {
                if (findResident(store_, residentId) == nullptr) {
                    sendError(response, "住户不存在");
                    return;
                }
                const ParkingSpace* used = findParkingByResident(store_, residentId); // 已分配车位
                if (used != nullptr && used->parkingId != parkingId) {
                    sendError(response, "该住户已经拥有其他车位");
                    return;
                }
            }
            space->residentId = residentId;
            store_.saveAllData();
            sendJson(response, "{\"ok\":true,\"item\":" + parkingJson(*space) + "}");
        });        server_.Get("/api/repairs", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            const string scope = textParam(request, "scope"); // all 或 mine
            const bool all = isAdmin() && scope != "mine";    // 管理员查看全部
            const string ownId = currentResidentId();         // 当前住户编号
            vector<const RepairRecord*> items;                // 过滤后的记录
            for (const RepairRecord& record : store_.repairs) {
                if (!all && record.residentId != ownId) {
                    continue;
                }
                items.push_back(&record);
            }
            // 先按状态分组，再按申请日期倒序；同一天的新工单编号更大，因此排在前面。
            sort(items.begin(), items.end(), [](const RepairRecord* left, const RepairRecord* right) {
                const int leftPriority = workOrderStatusPriority(left->status);
                const int rightPriority = workOrderStatusPriority(right->status);
                if (leftPriority != rightPriority) {
                    return leftPriority < rightPriority;
                }
                if (left->submitDate != right->submitDate) {
                    return left->submitDate > right->submitDate;
                }
                return left->repairId > right->repairId;
            });
            ostringstream json; // 报修列表
            json << "{\"ok\":true,\"items\":[";
            for (size_t index = 0; index < items.size(); ++index) {
                if (index > 0) {
                    json << ',';
                }
                json << repairJson(*items[index]);
            }
            json << "]}";
            sendJson(response, json.str());
        });

        server_.Post("/api/repairs/create", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            string residentId = textParam(request, "residentId"); // 报修住户
            if (!isAdmin()) {
                residentId = currentResidentId();
            }
            if (findResident(store_, residentId) == nullptr) {
                sendError(response, "住户不存在");
                return;
            }
            vector<int> ids; // 现有报修单号
            for (const RepairRecord& record : store_.repairs) {
                ids.push_back(record.repairId);
            }
            RepairRecord record; // 新报修
            record.repairId = nextIntegerId(ids);
            record.residentId = residentId;
            record.submitDate = textParam(request, "submitDate");
            if (record.submitDate.empty()) {
                record.submitDate = currentDate();
            }
            record.description = textParam(request, "description");
            record.status = "已受理待派单";
            record.reply = "物业已受理，正在安排维修人员。";
            record.acceptTime = currentDateTimeText();
            if (record.description.empty()) {
                sendError(response, "报修内容不能为空");
                return;
            }
            store_.repairs.push_back(record);
            store_.saveAllData();
            sendJson(response, "{\"ok\":true,\"item\":" + repairJson(record) + "}");
        });

        server_.Post("/api/repairs/process", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireAdmin(response)) {
                return;
            }
            const int repairId = intParam(request, "repairId"); // 目标报修单
            for (RepairRecord& record : store_.repairs) {
                if (record.repairId == repairId) {
                    record.status = textParam(request, "status");
                    record.reply = textParam(request, "reply");
                    if (record.status.empty() || record.reply.empty()) {
                        sendError(response, "处理状态和说明不能为空");
                        return;
                    }
                    // 按推进到的状态记录对应节点时间，兼容旧三级状态。
                    const string stamp = currentDateTimeText();
                    if (record.status == "已受理待派单" || record.status == "待处理") {
                        if (record.acceptTime.empty()) record.acceptTime = stamp;
                    } else if (record.status == "已派单师傅上门中" || record.status == "处理中") {
                        record.assignTime = stamp;
                    } else if (record.status == "现场维修处理中") {
                        record.onSiteTime = stamp;
                    } else if (record.status == "维修完成待确认") {
                        record.finishTime = stamp;
                    } else if (record.status == "已结案" || record.status == "已完成") {
                        record.closeTime = stamp;
                    }
                    store_.saveAllData();
                    sendJson(response, "{\"ok\":true,\"item\":" + repairJson(record) + "}");
                    return;
                }
            }
            sendError(response, "未找到报修单", 404);
        });

        server_.Get("/api/complaints", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            const string scope = textParam(request, "scope"); // all 或 mine
            const bool all = isAdmin() && scope != "mine";    // 管理员查看全部
            const string ownId = currentResidentId();         // 当前住户编号
            vector<const ComplaintRecord*> items;             // 过滤后的记录
            for (const ComplaintRecord& record : store_.complaints) {
                if (!all && record.residentId != ownId) {
                    continue;
                }
                items.push_back(&record);
            }
            // 先按状态分组，再按投诉日期倒序；同一天的新投诉编号更大，因此排在前面。
            sort(items.begin(), items.end(), [](const ComplaintRecord* left, const ComplaintRecord* right) {
                const int leftPriority = workOrderStatusPriority(left->status);
                const int rightPriority = workOrderStatusPriority(right->status);
                if (leftPriority != rightPriority) {
                    return leftPriority < rightPriority;
                }
                if (left->submitDate != right->submitDate) {
                    return left->submitDate > right->submitDate;
                }
                return left->complaintId > right->complaintId;
            });
            ostringstream json; // 投诉列表
            json << "{\"ok\":true,\"items\":[";
            for (size_t index = 0; index < items.size(); ++index) {
                if (index > 0) {
                    json << ',';
                }
                json << complaintJson(*items[index]);
            }
            json << "]}";
            sendJson(response, json.str());
        });

        server_.Post("/api/complaints/create", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            string residentId = textParam(request, "residentId"); // 投诉住户
            if (!isAdmin()) {
                residentId = currentResidentId();
            }
            if (findResident(store_, residentId) == nullptr) {
                sendError(response, "住户不存在");
                return;
            }
            vector<int> ids; // 现有投诉单号
            for (const ComplaintRecord& record : store_.complaints) {
                ids.push_back(record.complaintId);
            }
            ComplaintRecord record; // 新投诉
            record.complaintId = nextIntegerId(ids);
            record.residentId = residentId;
            record.submitDate = textParam(request, "submitDate");
            if (record.submitDate.empty()) {
                record.submitDate = currentDate();
            }
            record.description = textParam(request, "description");
            record.status = "已受理待跟进";
            record.reply = "物业已受理投诉，正在安排专人核实跟进。";
            record.acceptTime = currentDateTimeText();
            if (record.description.empty()) {
                sendError(response, "投诉内容不能为空");
                return;
            }
            store_.complaints.push_back(record);
            store_.saveAllData();
            sendJson(response, "{\"ok\":true,\"item\":" + complaintJson(record) + "}");
        });

        server_.Post("/api/complaints/process", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireAdmin(response)) {
                return;
            }
            const int complaintId = intParam(request, "complaintId"); // 目标投诉单
            for (ComplaintRecord& record : store_.complaints) {
                if (record.complaintId == complaintId) {
                    record.status = textParam(request, "status");
                    record.reply = textParam(request, "reply");
                    if (record.status.empty() || record.reply.empty()) {
                        sendError(response, "处理状态和回复不能为空");
                        return;
                    }
                    // 按推进到的状态写入对应节点时间，兼容历史三级状态。
                    const string stamp = currentDateTimeText();
                    if (record.status == "已受理待跟进" || record.status == "待处理") {
                        if (record.acceptTime.empty()) record.acceptTime = stamp;
                    } else if (record.status == "已分派专人核实" || record.status == "处理中") {
                        record.assignTime = stamp;
                    } else if (record.status == "核实中待反馈") {
                        record.verifyTime = stamp;
                    } else if (record.status == "处理完成待确认") {
                        record.resolveTime = stamp;
                    } else if (record.status == "已结案" || record.status == "已完成") {
                        record.closeTime = stamp;
                    }
                    store_.saveAllData();
                    sendJson(response, "{\"ok\":true,\"item\":" + complaintJson(record) + "}");
                    return;
                }
            }
            sendError(response, "未找到投诉单", 404);
        });        server_.Get("/api/fees", [this](const httplib::Request&, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            ostringstream json; // 收费项目列表
            json << "{\"ok\":true,\"items\":[";
            for (size_t index = 0; index < store_.feeItems.size(); ++index) {
                if (index > 0) {
                    json << ',';
                }
                json << feeJson(store_.feeItems[index]);
            }
            json << "]}";
            sendJson(response, json.str());
        });

        // 账单列表：管理员可查看全部，普通住户只能查看自己的账单。
        server_.Get("/api/bills", [this](const httplib::Request&, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            const bool admin = isAdmin();             // 是否管理员
            const string ownId = currentResidentId(); // 当前住户编号
            vector<const Bill*> items;                 // 过滤后的账单
            for (const Bill& bill : store_.bills) {
                if (!admin && bill.residentId != ownId) {
                    continue;
                }
                items.push_back(&bill);
            }
            sort(items.begin(), items.end(), [](const Bill* left, const Bill* right) {
                if (left->status != right->status) {
                    return left->status == "待缴费";
                }
                if (left->generateDate != right->generateDate) {
                    return left->generateDate > right->generateDate;
                }
                return left->billId > right->billId;
            });

            ostringstream json; // 账单列表
            json << "{\"ok\":true,\"items\":[";
            for (size_t index = 0; index < items.size(); ++index) {
                if (index > 0) {
                    json << ',';
                }
                json << billJson(*items[index]);
            }
            json << "]}";
            sendJson(response, json.str());
        });

        server_.Post("/api/fees/add", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireAdmin(response)) {
                return;
            }
            vector<string> ids; // 现有收费编号
            for (const FeeItem& item : store_.feeItems) {
                ids.push_back(item.feeId);
            }
            FeeItem item; // 新收费项目
            item.feeId = nextNumberedId(ids, "F");
            item.name = textParam(request, "name");
            item.amount = doubleParam(request, "amount", 0.0);
            item.unit = textParam(request, "unit");
            item.cycle = textParam(request, "cycle");
            if (item.name.empty() || item.amount <= 0 || item.unit.empty() || item.cycle.empty()) {
                sendError(response, "请完整填写收费项目信息");
                return;
            }
            store_.feeItems.push_back(item);
            store_.saveAllData();
            sendJson(response, "{\"ok\":true,\"item\":" + feeJson(item) + "}");
        });

        server_.Post("/api/fees/delete", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireAdmin(response)) {
                return;
            }
            const string feeId = textParam(request, "feeId"); // 目标收费项目
            const size_t oldSize = store_.feeItems.size();    // 删除前数量
            store_.feeItems.erase(remove_if(store_.feeItems.begin(), store_.feeItems.end(),
                                            [&feeId](const FeeItem& item) {
                                                return item.feeId == feeId;
                                            }),
                                  store_.feeItems.end());
            if (store_.feeItems.size() == oldSize) {
                sendError(response, "未找到收费项目", 404);
                return;
            }
            store_.saveAllData();
            sendJson(response, "{\"ok\":true}");
        });

        server_.Get("/api/arrears", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            const double minimum = doubleParam(request, "minimum", 0.0); // 最低欠费
            const bool admin = isAdmin();                               // 是否管理员
            const string ownId = currentResidentId();                   // 当前住户编号
            vector<const Resident*> items;                              // 欠费住户
            for (const Resident& resident : store_.residents) {
                if (!admin && resident.residentId != ownId) {
                    continue;
                }
                if (resident.arrearsAmount >= minimum && resident.arrearsAmount > 0) {
                    items.push_back(&resident);
                }
            }
            sort(items.begin(), items.end(), [](const Resident* left, const Resident* right) {
                return left->arrearsAmount > right->arrearsAmount;
            });
            ostringstream json; // 欠费列表
            json << "{\"ok\":true,\"items\":[";
            for (size_t index = 0; index < items.size(); ++index) {
                if (index > 0) {
                    json << ',';
                }
                json << residentJson(*items[index]);
            }
            json << "]}";
            sendJson(response, json.str());
        });

        // 管理员下发收费项目时只生成待缴账单，不立即扣减预付款。
        server_.Post("/api/fees/charge", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireAdmin(response)) {
                return;
            }
            const string residentId = textParam(request, "residentId"); // 住户编号
            const string feeId = textParam(request, "feeId");           // 收费项目
            Resident* resident = findResidentMutable(store_, residentId); // 目标住户
            const FeeItem* item = findFeeItem(store_, feeId);             // 收费项目
            if (resident == nullptr || item == nullptr) {
                sendError(response, "住户或收费项目不存在");
                return;
            }

            vector<string> billIds; // 现有账单编号
            for (const Bill& bill : store_.bills) {
                billIds.push_back(bill.billId);
            }

            Bill bill; // 新生成的待缴账单
            bill.billId = nextNumberedId(billIds, "B");
            bill.residentId = residentId;
            bill.feeItemId = item->feeId;
            bill.feeName = item->name;
            bill.amount = item->amount;
            bill.generateDate = currentDate();
            bill.status = "待缴费";
            bill.payDate.clear();
            store_.bills.push_back(bill);

            // 同步冗余的总欠费字段，账单明细以 bills 为主。
            resident->arrearsAmount += item->amount;
            store_.saveAllData();
            sendJson(response, "{\"ok\":true,\"message\":\"账单生成成功\",\"bill\":" +
                                   billJson(bill) + ",\"resident\":" + residentJson(*resident) + "}");
        });

        server_.Post("/api/fees/recharge", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            string residentId = textParam(request, "residentId"); // 住户编号
            if (!isAdmin()) {
                residentId = currentResidentId();
            }
            Resident* resident = findResidentMutable(store_, residentId); // 目标住户
            if (resident == nullptr) {
                sendError(response, "未找到住户", 404);
                return;
            }
            const double amount = doubleParam(request, "amount", 0.0); // 充值金额
            if (amount <= 0) {
                sendError(response, "充值金额必须大于 0");
                return;
            }
            resident->prepaidAmount += amount;
            store_.saveAllData();
            sendJson(response, "{\"ok\":true,\"item\":" + residentJson(*resident) + "}");
        });

        // 按账单缴费：优先使用预付款抵扣，余额不足时保留剩余待缴金额。
        server_.Post("/api/fees/pay", [this](const httplib::Request& request, httplib::Response& response) {
            if (!requireLogin(response)) {
                return;
            }
            const string billId = textParam(request, "billId"); // 目标账单
            Bill* bill = findBillMutable(store_, billId);        // 账单指针
            if (bill == nullptr) {
                sendError(response, "未找到账单", 404);
                return;
            }
            if (!isAdmin() && bill->residentId != currentResidentId()) {
                sendError(response, "只能缴纳自己的账单", 403);
                return;
            }
            if (bill->status == "已缴费") {
                sendError(response, "该账单已缴费，无需重复操作");
                return;
            }

            Resident* resident = findResidentMutable(store_, bill->residentId); // 账单所属住户
            if (resident == nullptr) {
                sendError(response, "账单所属住户不存在", 404);
                return;
            }

            bool complete = false;   // 是否已结清
            string message;          // 返回给前端的提示
            if (resident->prepaidAmount >= bill->amount) {
                resident->prepaidAmount -= bill->amount;
                resident->arrearsAmount -= bill->amount;
                if (fabs(resident->arrearsAmount) < 0.01) {
                    resident->arrearsAmount = 0.0;
                }
                bill->status = "已缴费";
                bill->payDate = currentDate();
                complete = true;
                message = "账单已使用预付款全额抵扣";
            } else {
                const double deducted = resident->prepaidAmount; // 本次可抵扣金额
                const double unpaid = bill->amount - deducted;   // 剩余待缴金额
                resident->arrearsAmount -= deducted;
                if (fabs(resident->arrearsAmount) < 0.01) {
                    resident->arrearsAmount = 0.0;
                }
                resident->prepaidAmount = 0.0;
                bill->amount = unpaid;
                message = "预付款已抵扣 " + formatMoney(deducted) + " 元，剩余 " +
                          formatMoney(unpaid) + " 元仍待缴";
            }

            store_.saveAllData();
            sendJson(response, "{\"ok\":true,\"message\":" + jsonText(message) +
                                   ",\"complete\":" + (complete ? "true" : "false") +
                                   ",\"bill\":" + billJson(*bill) +
                                   ",\"resident\":" + residentJson(*resident) + "}");
        });

        server_.set_error_handler([](const httplib::Request&, httplib::Response& response) {
            if (response.status == 404) {
                sendError(response, "接口或页面不存在", 404);
            }
        });
    }
};

int runPropertyWebServer(DataStore& store, const string& webRoot, int startPort, bool openBrowser) {
    PropertyWebApplication application(store, webRoot);
    return application.start(startPort, openBrowser);
}