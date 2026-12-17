#include "data_store.h"

#include "input_utils.h"

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

using namespace std;

namespace {
// 生成带固定位数的编号，例如 R + 1 + 三位补零 = R001。
string makeId(const string& prefix, int number, int width) {
    ostringstream output; // 编号拼接流
    output << prefix << setw(width) << setfill('0') << number;
    return output.str();
}
} // namespace

DataStore::DataStore(string dataDirectory)
    : dataDirectory_(std::move(dataDirectory)) {
}

bool DataStore::initialize() {
    error_code error; // 接收文件系统错误码
    filesystem::create_directories(dataDirectory_, error);
    if (error) {
        cout << "无法创建数据目录：" << dataDirectory_ << '\n';
        return false;
    }

    // residents.txt 是核心数据文件。它不存在说明是第一次运行，系统自动生成演示数据。
    const bool firstRun = !filesystem::exists(filePath("residents.txt"));
    if (firstRun) {
        seedSampleData();
        saveAllData();
        cout << "首次运行：已自动生成 120 名住户和示例业务数据。\n";
        return true;
    }

    loadCommunity();
    loadRoomTypes();
    loadResidents();
    loadAccounts();
    loadRepairs();
    loadComplaints();
    loadParkingSpaces();
    loadFeeItems();
    loadBills();

    // 如果账号文件缺失，则根据现有住户重新创建默认账号，避免无法登录。
    bool accountRecovered = false; // 是否补充了缺失账号
    if (accounts.empty()) {
        createDefaultAccounts();
        accountRecovered = true;
    }

    // 即使账号文件存在，也保证管理员账号可用。
    bool hasAdmin = false; // 是否找到管理员账号
    for (const Account& account : accounts) {
        if (account.role == UserRole::Admin) {
            hasAdmin = true;
            break;
        }
    }
    if (!hasAdmin) {
        accounts.push_back({"admin", "admin123", UserRole::Admin, ""});
        accountRecovered = true;
    }

    if (accountRecovered) {
        saveAllData();
    }
    return true;
}

void DataStore::saveAllData() const {
    saveCommunity();
    saveRoomTypes();
    saveResidents();
    saveAccounts();
    saveRepairs();
    saveComplaints();
    saveParkingSpaces();
    saveFeeItems();
    saveBills();
}

string DataStore::filePath(const string& fileName) const {
    return (filesystem::path(dataDirectory_) / fileName).string();
}

vector<string> DataStore::splitLine(const string& line) {
    vector<string> fields; // 保存拆分后的字段
    size_t start = 0;      // 当前字段开始位置
    while (true) {
        const size_t separator = line.find('|', start); // 下一个分隔符位置
        if (separator == string::npos) {
            fields.push_back(line.substr(start));
            break;
        }
        fields.push_back(line.substr(start, separator - start));
        start = separator + 1;
    }
    return fields;
}

string DataStore::cleanField(const string& text) {
    return sanitizeText(text);
}

void DataStore::seedSampleData() {
    // 1. 小区基本资料。
    community = {"幸福家园", 12, "南京市栖霞区幸福路 88 号", 186000.0};

    // 2. 四种典型房型。
    roomTypes = {
        {"T01", "一室一厅", 52.5},
        {"T02", "两室一厅", 78.0},
        {"T03", "三室两厅", 118.5},
        {"T04", "四室两厅", 145.0}
    };

    // 3. 生成 120 名住户。数组组合可以生成较自然且可重复的演示姓名。
    const string surnames[] = {
        "张", "王", "李", "赵", "陈", "刘", "杨", "黄", "周", "吴",
        "徐", "孙", "胡", "朱", "高", "林", "何", "郭", "马", "罗"
    }; // 姓氏数组
    const string givenNames[] = {
        "伟", "芳", "娜", "敏", "静", "磊", "洋", "勇", "艳", "杰",
        "涛", "雪", "鹏", "丽", "强", "婷"
    }; // 名字数组

    residents.clear();
    for (int index = 1; index <= 120; ++index) {
        Resident resident; // 当前生成的住户
        resident.residentId = makeId("R", index, 3);
        resident.name = surnames[(index - 1) % 20] + givenNames[(index - 1) % 16];
        resident.phone = "138" + makeId("", 10000000 + index, 8);
        const int building = (index - 1) % 12 + 1; // 楼栋号
        const int unit = (index - 1) / 12 + 1;     // 单元号
        const int room = 101 + (index - 1) % 4;    // 房间号
        resident.address = to_string(building) + "栋" + to_string(unit) + "单元" +
                           to_string(room) + "室";
        resident.roomTypeId = roomTypes[(index - 1) % roomTypes.size()].roomTypeId;
        resident.prepaidAmount = 100.0 + (index % 4) * 150.0;

        // 初始状态所有住户均无欠费；欠费由后续下发账单产生。
        resident.arrearsAmount = 0.0;
        residents.push_back(resident);
    }

    // 4. 管理员和每位住户各有一个登录账号，合计 121 个账号。
    createDefaultAccounts();

    // 5. 生成 80 个车位，前 60 个分配给住户，其余保持空闲。
    parkingSpaces.clear();
    for (int index = 1; index <= 80; ++index) {
        ParkingSpace space; // 当前生成的车位
        space.parkingId = makeId("P", index, 3);
        space.residentId = index <= 60 ? makeId("R", index, 3) : "";
        space.location = string("地下一层 ") + (index <= 40 ? "A 区" : "B 区");
        space.monthlyFee = index <= 40 ? 180.0 : 150.0;
        parkingSpaces.push_back(space);
    }

    // 6. 报修示例数据。
    repairs.clear();
    const string repairDescriptions[] = {
        "厨房水龙头漏水", "客厅灯不亮", "门锁损坏", "卫生间下水缓慢",
        "阳台窗户关不严", "电梯按键失灵", "墙面渗水", "空调插座无电",
        "楼道声控灯损坏", "洗衣机排水管漏水", "卧室门铰链松动", "燃气灶打不着火"
    }; // 报修内容数组
    const string repairStatuses[] = {
        "已受理待派单", "已派单师傅上门中", "现场维修处理中", "维修完成待确认", "已结案"
    }; // 报修状态数组（5 级流程）
    for (int index = 0; index < 12; ++index) {
        RepairRecord record; // 当前报修记录
        const string day = "2026-12-0" + to_string(index % 7 + 1);
        const int stage = index % 5; // 当前流程节点：0 受理 → 4 结案
        record.repairId = index + 1;
        record.residentId = makeId("R", index + 1, 3);
        record.submitDate = day;
        record.description = repairDescriptions[index];
        record.status = repairStatuses[stage];
        // 按当前节点补齐已走过的时间戳，使详情时间线展示完整。
        record.acceptTime = day + " 09:00:00";
        if (stage >= 1) record.assignTime = day + " 10:00:00";
        if (stage >= 2) record.onSiteTime = day + " 11:00:00";
        if (stage >= 3) record.finishTime = day + " 14:00:00";
        if (stage >= 4) record.closeTime = day + " 16:00:00";
        record.reply = record.status == "已结案" ? "维修人员已处理完成。" : "已受理，请等待处理。";
        repairs.push_back(record);
    }

    // 7. 投诉示例数据。
    complaints.clear();
    const string complaintDescriptions[] = {
        "夜间装修噪声较大", "楼道堆放杂物", "高空抛物", "停车位被占用",
        "绿化带缺少维护", "垃圾清运不及时", "门禁系统故障", "宠物未栓绳",
        "公共区域照明不足", "电动车违规充电", "电梯运行有异响", "快递柜位置不合理"
    }; // 投诉内容数组
    const string complaintStatuses[] = {
        "已受理待跟进", "已分派专人核实", "核实中待反馈", "处理完成待确认", "已结案"
    }; // 投诉状态数组（5 级流程）
    for (int index = 0; index < 12; ++index) {
        ComplaintRecord record; // 当前投诉记录
        const string day = "2026-12-0" + to_string(index % 7 + 1);
        const int stage = (index + 2) % 5; // 当前流程节点：0 受理 → 4 结案
        record.complaintId = index + 1;
        record.residentId = makeId("R", index + 6, 3);
        record.submitDate = day;
        record.description = complaintDescriptions[index];
        record.status = complaintStatuses[stage];
        // 按当前节点补齐已走过的时间戳，使投诉时间线展示完整。
        record.acceptTime = day + " 09:30:00";
        if (stage >= 1) record.assignTime = day + " 10:30:00";
        if (stage >= 2) record.verifyTime = day + " 13:00:00";
        if (stage >= 3) record.resolveTime = day + " 15:00:00";
        if (stage >= 4) record.closeTime = day + " 17:00:00";
        record.reply = record.status == "已结案" ? "物业已协调处理完毕。" : "物业正在跟进。";
        complaints.push_back(record);
    }

    // 8. 物业收费项目。
    feeItems = {
        {"F001", "物业管理费", 180.0, "元/月", "每月"},
        {"F002", "电梯维护费", 30.0, "元/月", "每月"},
        {"F003", "公共照明费", 15.0, "元/月", "每月"},
        {"F004", "停车管理费", 180.0, "元/月", "每月"},
        {"F005", "二次供水费", 25.0, "元/月", "每月"},
        {"F006", "年度公共维修费", 120.0, "元/年", "每年"}
    };
}

void DataStore::createDefaultAccounts() {
    accounts.clear();
    // 管理员账号：登录名 admin，密码 admin123。
    accounts.push_back({"admin", "admin123", UserRole::Admin, ""});

    // 每位住户使用自己的住户编号登录，演示密码统一为 123456。
    for (const Resident& resident : residents) {
        accounts.push_back({resident.residentId, "123456", UserRole::Resident, resident.residentId});
    }
}

void DataStore::loadCommunity() {
    ifstream input(filePath("community.txt")); // 小区资料文件
    if (!input) {
        community = {"幸福家园", 12, "南京市栖霞区幸福路 88 号", 186000.0};
        return;
    }

    string line; // 文件中的一行
    if (!getline(input, line)) {
        return;
    }
    const vector<string> fields = splitLine(line); // 拆分后的字段
    if (fields.size() != 4) {
        return;
    }
    try {
        community.name = trim(fields[0]);
        community.buildingCount = stoi(trim(fields[1]));
        community.address = trim(fields[2]);
        community.totalArea = stod(trim(fields[3]));
    } catch (const exception&) {
        cout << "community.txt 格式有误，已保留默认小区资料。\n";
    }
}

void DataStore::loadRoomTypes() {
    roomTypes.clear();
    ifstream input(filePath("room_types.txt")); // 房型资料文件
    if (!input) {
        return;
    }

    string line; // 文件中的一行
    while (getline(input, line)) {
        const vector<string> fields = splitLine(line); // 拆分后的字段
        if (fields.size() != 3) {
            continue;
        }
        try {
            roomTypes.push_back({trim(fields[0]), trim(fields[1]), stod(trim(fields[2]))});
        } catch (const exception&) {
            cout << "跳过一条格式错误的房型记录。\n";
        }
    }
}

void DataStore::loadResidents() {
    residents.clear();
    ifstream input(filePath("residents.txt")); // 住户资料文件
    if (!input) {
        return;
    }

    string line; // 文件中的一行
    while (getline(input, line)) {
        const vector<string> fields = splitLine(line); // 拆分后的字段
        if (fields.size() != 7) {
            continue;
        }
        try {
            Resident resident; // 当前读取的住户
            resident.residentId = trim(fields[0]);
            resident.name = trim(fields[1]);
            resident.phone = trim(fields[2]);
            resident.address = trim(fields[3]);
            resident.roomTypeId = trim(fields[4]);
            resident.prepaidAmount = stod(trim(fields[5]));
            resident.arrearsAmount = stod(trim(fields[6]));
            residents.push_back(resident);
        } catch (const exception&) {
            cout << "跳过一条格式错误的住户记录。\n";
        }
    }
}

void DataStore::loadAccounts() {
    accounts.clear();
    ifstream input(filePath("accounts.txt")); // 登录账号文件
    if (!input) {
        return;
    }

    string line; // 文件中的一行
    while (getline(input, line)) {
        const vector<string> fields = splitLine(line); // 拆分后的字段
        if (fields.size() != 4) {
            continue;
        }
        accounts.push_back({trim(fields[0]), trim(fields[1]), userRoleFromString(trim(fields[2])),
                            trim(fields[3])});
    }
}

void DataStore::loadRepairs() {
    repairs.clear();
    ifstream input(filePath("repairs.txt")); // 报修记录文件
    if (!input) {
        return;
    }

    string line; // 文件中的一行
    while (getline(input, line)) {
        const vector<string> fields = splitLine(line); // 拆分后的字段
        // 兼容旧格式（6 字段）与含流程时间的新格式（11 字段）。
        if (fields.size() != 6 && fields.size() != 11) {
            continue;
        }
        try {
            RepairRecord record; // 当前读取的报修单
            record.repairId = stoi(trim(fields[0]));
            record.residentId = trim(fields[1]);
            record.submitDate = trim(fields[2]);
            record.description = trim(fields[3]);
            record.status = trim(fields[4]);
            record.reply = trim(fields[5]);
            if (fields.size() == 11) {
                record.acceptTime = trim(fields[6]);
                record.assignTime = trim(fields[7]);
                record.onSiteTime = trim(fields[8]);
                record.finishTime = trim(fields[9]);
                record.closeTime = trim(fields[10]);
            }
            repairs.push_back(record);
        } catch (const exception&) {
            cout << "跳过一条格式错误的报修记录。\n";
        }
    }
}

void DataStore::loadComplaints() {
    complaints.clear();
    ifstream input(filePath("complaints.txt")); // 投诉记录文件
    if (!input) {
        return;
    }

    string line; // 文件中的一行
    while (getline(input, line)) {
        const vector<string> fields = splitLine(line); // 拆分后的字段
        // 兼容旧格式（6/7 字段）与含完整流程时间的新格式（11 字段）。
        if (fields.size() != 6 && fields.size() != 7 && fields.size() != 11) {
            continue;
        }
        try {
            ComplaintRecord record; // 当前读取的投诉单
            record.complaintId = stoi(trim(fields[0]));
            record.residentId = trim(fields[1]);
            record.submitDate = trim(fields[2]);
            record.description = trim(fields[3]);
            record.status = trim(fields[4]);
            record.reply = trim(fields[5]);
            if (fields.size() >= 7) {
                record.acceptTime = trim(fields[6]);
            }
            if (fields.size() == 11) {
                record.assignTime = trim(fields[7]);
                record.verifyTime = trim(fields[8]);
                record.resolveTime = trim(fields[9]);
                record.closeTime = trim(fields[10]);
            }
            complaints.push_back(record);
        } catch (const exception&) {
            cout << "跳过一条格式错误的投诉记录。\n";
        }
    }
}

void DataStore::loadParkingSpaces() {
    parkingSpaces.clear();
    ifstream input(filePath("parking_spaces.txt")); // 车位资料文件
    if (!input) {
        return;
    }

    string line; // 文件中的一行
    while (getline(input, line)) {
        const vector<string> fields = splitLine(line); // 拆分后的字段
        if (fields.size() != 4) {
            continue;
        }
        try {
            parkingSpaces.push_back(
                {trim(fields[0]), trim(fields[1]), trim(fields[2]), stod(trim(fields[3]))});
        } catch (const exception&) {
            cout << "跳过一条格式错误的车位记录。\n";
        }
    }
}

void DataStore::loadFeeItems() {
    feeItems.clear();
    ifstream input(filePath("fee_items.txt")); // 收费项目文件
    if (!input) {
        return;
    }

    string line; // 文件中的一行
    while (getline(input, line)) {
        const vector<string> fields = splitLine(line); // 拆分后的字段
        if (fields.size() != 5) {
            continue;
        }
        try {
            feeItems.push_back(
                {trim(fields[0]), trim(fields[1]), stod(trim(fields[2])),
                 trim(fields[3]), trim(fields[4])});
        } catch (const exception&) {
            cout << "跳过一条格式错误的收费项目记录。\n";
        }
    }
}

void DataStore::loadBills() {
    bills.clear();
    ifstream input(filePath("bills.txt")); // 账单文件，首次运行时不存在属正常情况
    if (!input) {
        return;
    }

    string line; // 文件中的一行
    while (getline(input, line)) {
        const vector<string> fields = splitLine(line); // 拆分后的字段
        if (fields.size() != 8) {
            continue;
        }
        try {
            bills.push_back({trim(fields[0]), trim(fields[1]), trim(fields[2]),
                             trim(fields[3]), stod(trim(fields[4])), trim(fields[5]),
                             trim(fields[6]), trim(fields[7])});
        } catch (const exception&) {
            cout << "跳过一条格式错误的账单记录。\n";
        }
    }
}

void DataStore::saveCommunity() const {
    ofstream output(filePath("community.txt")); // 小区资料输出文件
    if (!output) {
        cout << "无法保存 community.txt。\n";
        return;
    }
    output << cleanField(community.name) << '|' << community.buildingCount << '|'
           << cleanField(community.address) << '|' << fixed << setprecision(2)
           << community.totalArea << '\n';
}

void DataStore::saveRoomTypes() const {
    ofstream output(filePath("room_types.txt")); // 房型资料输出文件
    if (!output) {
        cout << "无法保存 room_types.txt。\n";
        return;
    }
    for (const RoomType& roomType : roomTypes) {
        output << cleanField(roomType.roomTypeId) << '|' << cleanField(roomType.typeName) << '|'
               << fixed << setprecision(2) << roomType.buildingArea << '\n';
    }
}

void DataStore::saveResidents() const {
    ofstream output(filePath("residents.txt")); // 住户资料输出文件
    if (!output) {
        cout << "无法保存 residents.txt。\n";
        return;
    }
    for (const Resident& resident : residents) {
        output << cleanField(resident.residentId) << '|' << cleanField(resident.name) << '|'
               << cleanField(resident.phone) << '|' << cleanField(resident.address) << '|'
               << cleanField(resident.roomTypeId) << '|' << fixed << setprecision(2)
               << resident.prepaidAmount << '|' << resident.arrearsAmount << '\n';
    }
}

void DataStore::saveAccounts() const {
    ofstream output(filePath("accounts.txt")); // 登录账号输出文件
    if (!output) {
        cout << "无法保存 accounts.txt。\n";
        return;
    }
    for (const Account& account : accounts) {
        output << cleanField(account.loginName) << '|' << cleanField(account.password) << '|'
               << userRoleToString(account.role) << '|' << cleanField(account.residentId) << '\n';
    }
}

void DataStore::saveRepairs() const {
    ofstream output(filePath("repairs.txt")); // 报修记录输出文件
    if (!output) {
        cout << "无法保存 repairs.txt。\n";
        return;
    }
    for (const RepairRecord& record : repairs) {
        output << record.repairId << '|' << cleanField(record.residentId) << '|'
               << cleanField(record.submitDate) << '|' << cleanField(record.description) << '|'
               << cleanField(record.status) << '|' << cleanField(record.reply) << '|'
               << cleanField(record.acceptTime) << '|' << cleanField(record.assignTime) << '|'
               << cleanField(record.onSiteTime) << '|' << cleanField(record.finishTime) << '|'
               << cleanField(record.closeTime) << '\n';
    }
}

void DataStore::saveComplaints() const {
    ofstream output(filePath("complaints.txt")); // 投诉记录输出文件
    if (!output) {
        cout << "无法保存 complaints.txt。\n";
        return;
    }
    for (const ComplaintRecord& record : complaints) {
        output << record.complaintId << '|' << cleanField(record.residentId) << '|'
               << cleanField(record.submitDate) << '|' << cleanField(record.description) << '|'
               << cleanField(record.status) << '|' << cleanField(record.reply) << '|'
               << cleanField(record.acceptTime) << '|' << cleanField(record.assignTime) << '|'
               << cleanField(record.verifyTime) << '|' << cleanField(record.resolveTime) << '|'
               << cleanField(record.closeTime) << '\n';
    }
}

void DataStore::saveParkingSpaces() const {
    ofstream output(filePath("parking_spaces.txt")); // 车位资料输出文件
    if (!output) {
        cout << "无法保存 parking_spaces.txt。\n";
        return;
    }
    for (const ParkingSpace& space : parkingSpaces) {
        output << cleanField(space.parkingId) << '|' << cleanField(space.residentId) << '|'
               << cleanField(space.location) << '|' << fixed << setprecision(2)
               << space.monthlyFee << '\n';
    }
}

void DataStore::saveFeeItems() const {
    ofstream output(filePath("fee_items.txt")); // 收费项目输出文件
    if (!output) {
        cout << "无法保存 fee_items.txt。\n";
        return;
    }
    for (const FeeItem& item : feeItems) {
        output << cleanField(item.feeId) << '|' << cleanField(item.name) << '|' << fixed
               << setprecision(2) << item.amount << '|' << cleanField(item.unit) << '|'
               << cleanField(item.cycle) << '\n';
    }
}

void DataStore::saveBills() const {
    ofstream output(filePath("bills.txt")); // 账单输出文件
    if (!output) {
        cout << "无法保存 bills.txt。\n";
        return;
    }
    for (const Bill& bill : bills) {
        output << cleanField(bill.billId) << '|' << cleanField(bill.residentId) << '|'
               << cleanField(bill.feeItemId) << '|' << cleanField(bill.feeName) << '|'
               << fixed << setprecision(2) << bill.amount << '|'
               << cleanField(bill.generateDate) << '|' << cleanField(bill.status) << '|'
               << cleanField(bill.payDate) << '\n';
    }
}