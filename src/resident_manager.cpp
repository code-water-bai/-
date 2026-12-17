#include "resident_manager.h"

#include "input_utils.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

using namespace std;

namespace {
// 删除 vector 中所有满足条件的元素。C++17 没有 erase_if，因此封装这个常用操作。
template <typename T, typename Predicate>
void eraseIf(vector<T>& values, Predicate predicate) {
    values.erase(remove_if(values.begin(), values.end(), predicate), values.end());
}

// 生成固定宽度编号，例如 R001。
string makeNumberedId(const string& prefix, int number, int width = 3) {
    ostringstream output; // 编号拼接流
    output << prefix << setw(width) << setfill('0') << number;
    return output.str();
}

// 询问用户是否确认执行危险操作。
bool confirmAction(const string& message) {
    const string answer = readLine(message + "（输入 y 确认，其他任意内容取消）：", true); // 用户回答
    return answer == "y" || answer == "Y";
}
} // namespace

ResidentOverview buildResidentOverview(const DataStore& store, const string& residentId) {
    ResidentOverview overview; // 聚合结果

    // 车位：一位住户最多一个车位，找到即填充。
    for (const ParkingSpace& space : store.parkingSpaces) {
        if (space.residentId == residentId) {
            overview.parkingId = space.parkingId;
            overview.parkingLocation = space.location;
            overview.parkingMonthlyFee = space.monthlyFee;
            break;
        }
    }

    // 待缴账单：统计数量并累加金额。
    for (const Bill& bill : store.bills) {
        if (bill.residentId == residentId && bill.status == "待缴费") {
            ++overview.pendingBills;
            overview.pendingBillAmount += bill.amount;
        }
    }

    // 报修与投诉：分别统计总数和未完成数。
    for (const RepairRecord& record : store.repairs) {
        if (record.residentId == residentId) {
            ++overview.repairs;
            if (record.status != "已完成") {
                ++overview.openRepairs;
            }
        }
    }
    for (const ComplaintRecord& record : store.complaints) {
        if (record.residentId == residentId) {
            ++overview.complaints;
            if (record.status != "已完成") {
                ++overview.openComplaints;
            }
        }
    }
    return overview;
}

ResidentManager::ResidentManager(DataStore& store)
    : store_(store) {
}

void ResidentManager::showCommunityInfo() const {
    printSeparator();
    cout << "小区基本资料\n";
    printSeparator();
    cout << "小区名称    ：" << store_.community.name << '\n';
    cout << "楼宇总数    ：" << store_.community.buildingCount << " 栋\n";
    cout << "小区地址    ：" << store_.community.address << '\n';
    cout << "总建筑面积  ：" << fixed << setprecision(2) << store_.community.totalArea << " 平方米\n";
    cout << "房型种类    ：" << store_.roomTypes.size() << " 种\n";
    cout << "住户总数    ：" << store_.residents.size() << " 人\n";
}

void ResidentManager::editCommunityInfo() {
    showCommunityInfo();
    cout << "\n请输入新的小区资料。\n";
    store_.community.name = readLine("小区名称：");
    store_.community.buildingCount = readInt("楼宇总数：", 1, 10000);
    store_.community.address = readLine("小区地址：");
    store_.community.totalArea = readDouble("总建筑面积（平方米）：", 1.0, 100000000.0);
    store_.saveAllData();
    cout << "小区资料修改成功，并已保存到文件。\n";
}

const Resident* ResidentManager::findResidentById(const string& residentId) const {
    // 线性查找：依次比较住户编号。住户数量只有 120 左右，时间开销很小。
    for (const Resident& resident : store_.residents) {
        if (resident.residentId == residentId) {
            return &resident;
        }
    }
    return nullptr;
}

Resident* ResidentManager::findResidentByIdMutable(const string& residentId) {
    for (Resident& resident : store_.residents) {
        if (resident.residentId == residentId) {
            return &resident;
        }
    }
    return nullptr;
}

const ParkingSpace* ResidentManager::findParkingByResidentId(const string& residentId) const {
    for (const ParkingSpace& space : store_.parkingSpaces) {
        if (!residentId.empty() && space.residentId == residentId) {
            return &space;
        }
    }
    return nullptr;
}

const RoomType* ResidentManager::findRoomTypeById(const string& roomTypeId) const {
    for (const RoomType& roomType : store_.roomTypes) {
        if (roomType.roomTypeId == roomTypeId) {
            return &roomType;
        }
    }
    return nullptr;
}

bool ResidentManager::roomTypeExists(const string& roomTypeId) const {
    return findRoomTypeById(roomTypeId) != nullptr;
}

void ResidentManager::listRoomTypes() const {
    printSeparator();
    cout << padCell("房型编号", 12) << padCell("房型名称", 20) << "建筑面积(平方米)\n";
    printSeparator();
    for (const RoomType& roomType : store_.roomTypes) {
        cout << padCell(roomType.roomTypeId, 12) << padCell(roomType.typeName, 20)
             << fixed << setprecision(2) << roomType.buildingArea << '\n';
    }
    cout << "共 " << store_.roomTypes.size() << " 种房型。\n";
}

void ResidentManager::addRoomType() {
    RoomType roomType; // 新增加的房型
    roomType.roomTypeId = nextRoomTypeId();
    cout << "系统分配新编号：" << roomType.roomTypeId << '\n';
    roomType.typeName = readLine("房型名称：");
    roomType.buildingArea = readDouble("单套建筑面积（平方米）：", 1.0, 10000.0);
    store_.roomTypes.push_back(roomType);
    store_.saveAllData();
    cout << "房型增加成功，并已保存到文件。\n";
}

void ResidentManager::editRoomType() {
    listRoomTypes();
    const string roomTypeId = readLine("请输入要修改的房型编号："); // 目标房型编号
    const RoomType* found = findRoomTypeById(roomTypeId);               // 找到的房型
    if (found == nullptr) {
        cout << "未找到该房型。\n";
        return;
    }

    const RoomType oldRoomType = *found; // 先复制，避免修改时迭代器/指针使用混乱
    for (RoomType& roomType : store_.roomTypes) {
        if (roomType.roomTypeId == roomTypeId) {
            cout << "当前名称：" << oldRoomType.typeName << "，当前面积："
                 << fixed << setprecision(2) << oldRoomType.buildingArea << '\n';
            roomType.typeName = readLine("新房型名称：");
            roomType.buildingArea = readDouble("新建筑面积（平方米）：", 1.0, 10000.0);
            store_.saveAllData();
            cout << "房型修改成功，并已保存到文件。\n";
            return;
        }
    }
}

void ResidentManager::deleteRoomType() {
    listRoomTypes();
    const string roomTypeId = readLine("请输入要删除的房型编号："); // 目标房型编号
    if (!roomTypeExists(roomTypeId)) {
        cout << "未找到该房型。\n";
        return;
    }

    // 删除前检查引用关系，防止住户指向一个不存在的房型。
    const auto used = find_if(store_.residents.begin(), store_.residents.end(),
                              [&roomTypeId](const Resident& resident) {
                                  return resident.roomTypeId == roomTypeId;
                              });
    if (used != store_.residents.end()) {
        cout << "该房型仍被住户使用，不能删除。请先修改相关住户的房型。\n";
        return;
    }
    if (!confirmAction("确认删除房型 " + roomTypeId)) {
        cout << "已取消删除。\n";
        return;
    }

    eraseIf(store_.roomTypes, [&roomTypeId](const RoomType& roomType) {
        return roomType.roomTypeId == roomTypeId;
    });
    store_.saveAllData();
    cout << "房型删除成功，并已保存到文件。\n";
}

void ResidentManager::listResidents() const {
    printSeparator();
    cout << padCell("编号", 10) << padCell("姓名", 14) << padCell("电话", 17)
         << padCell("房型", 12) << padCell("预付款", 14) << "欠费\n";
    printSeparator();
    for (const Resident& resident : store_.residents) {
        cout << padCell(resident.residentId, 10) << padCell(resident.name, 14)
             << padCell(resident.phone, 17) << padCell(resident.roomTypeId, 12)
             << padCell(formatMoney(resident.prepaidAmount), 14)
             << formatMoney(resident.arrearsAmount) << '\n';
    }
    cout << "共 " << store_.residents.size() << " 名住户。\n";
}

void ResidentManager::searchResidents() const {
    const string keyword = readLine("输入住户编号或姓名关键字："); // 查询关键字
    printSeparator();
    cout << padCell("编号", 10) << padCell("姓名", 14) << padCell("电话", 17)
         << padCell("地址", 30) << "欠费\n";
    printSeparator();

    int resultCount = 0; // 匹配记录数
    for (const Resident& resident : store_.residents) {
        // find 返回的不是 npos，说明姓名包含关键字；编号采用完全匹配或包含匹配均可。
        if (resident.residentId.find(keyword) != string::npos ||
            resident.name.find(keyword) != string::npos) {
            cout << padCell(resident.residentId, 10) << padCell(resident.name, 14)
                 << padCell(resident.phone, 17) << padCell(resident.address, 30)
                 << formatMoney(resident.arrearsAmount) << '\n';
            ++resultCount;
        }
    }
    cout << "共找到 " << resultCount << " 条记录。\n";
}

void ResidentManager::addResident() {
    if (store_.roomTypes.empty()) {
        cout << "系统中没有房型，请先增加房型。\n";
        return;
    }

    Resident resident; // 新增加的住户
    resident.residentId = nextResidentId();
    cout << "系统分配新住户编号：" << resident.residentId << '\n';
    resident.name = readLine("住户姓名：");
    resident.phone = readLine("联系电话：");
    resident.address = readLine("联系地址：");

    listRoomTypes();
    while (true) {
        resident.roomTypeId = readLine("请输入房型编号：");
        if (roomTypeExists(resident.roomTypeId)) {
            break;
        }
        cout << "房型编号不存在，请重新输入。\n";
    }
    resident.prepaidAmount = readAmount("预付款金额：");
    resident.arrearsAmount = readAmount("欠费金额：");

    store_.residents.push_back(resident);
    // 新住户的登录名与住户编号相同，默认密码为 123456。
    store_.accounts.push_back(
        {resident.residentId, "123456", UserRole::Resident, resident.residentId});
    store_.saveAllData();
    cout << "住户增加成功。登录账号为 " << resident.residentId << "，默认密码为 123456。\n";
}

void ResidentManager::editResident() {
    const string residentId = readLine("请输入要修改的住户编号："); // 目标住户编号
    Resident* resident = findResidentByIdMutable(residentId);       // 可修改住户指针
    if (resident == nullptr) {
        cout << "未找到该住户。\n";
        return;
    }

    showResidentInfo(*resident);
    cout << "\n请输入新的资料。\n";
    resident->name = readLine("姓名：");
    resident->phone = readLine("联系电话：");
    resident->address = readLine("联系地址：");

    listRoomTypes();
    while (true) {
        const string roomTypeId = readLine("房型编号："); // 新房型编号
        if (roomTypeExists(roomTypeId)) {
            resident->roomTypeId = roomTypeId;
            break;
        }
        cout << "房型编号不存在，请重新输入。\n";
    }
    resident->prepaidAmount = readAmount("预付款金额：");
    resident->arrearsAmount = readAmount("欠费金额：");
    store_.saveAllData();
    cout << "住户资料修改成功，并已保存到文件。\n";
}

void ResidentManager::editOwnProfile(const string& residentId) {
    Resident* resident = findResidentByIdMutable(residentId); // 当前登录住户
    if (resident == nullptr) {
        cout << "未找到当前登录住户的资料。\n";
        return;
    }

    showResidentInfo(*resident);
    cout << "\n普通住户只能修改姓名、电话和联系地址。\n";
    resident->name = readLine("新姓名：");
    resident->phone = readLine("新联系电话：");
    resident->address = readLine("新联系地址：");
    store_.saveAllData();
    cout << "个人资料修改成功，并已保存到文件。\n";
}

void ResidentManager::deleteResident() {
    const string residentId = readLine("请输入要删除的住户编号："); // 目标住户编号
    const Resident* resident = findResidentById(residentId);         // 目标住户
    if (resident == nullptr) {
        cout << "未找到该住户。\n";
        return;
    }

    cout << "将删除住户：" << resident->name << "（" << resident->residentId << "）\n";
    if (!confirmAction("确认删除该住户及其关联记录")) {
        cout << "已取消删除。\n";
        return;
    }

    // 车位保留，但解除与该住户的关联。
    for (ParkingSpace& space : store_.parkingSpaces) {
        if (space.residentId == residentId) {
            space.residentId.clear();
        }
    }

    // 删除关联的登录账号、报修和投诉记录，避免产生孤立数据。
    eraseIf(store_.accounts, [&residentId](const Account& account) {
        return account.role == UserRole::Resident && account.residentId == residentId;
    });
    eraseIf(store_.repairs, [&residentId](const RepairRecord& record) {
        return record.residentId == residentId;
    });
    eraseIf(store_.complaints, [&residentId](const ComplaintRecord& record) {
        return record.residentId == residentId;
    });
    eraseIf(store_.residents, [&residentId](const Resident& item) {
        return item.residentId == residentId;
    });

    store_.saveAllData();
    cout << "住户及关联记录已删除。\n";
}

void ResidentManager::showResidentInfo(const Resident& resident) const {
    const RoomType* roomType = findRoomTypeById(resident.roomTypeId); // 对应房型
    const ParkingSpace* parking = findParkingByResidentId(resident.residentId); // 对应车位

    printSeparator();
    cout << "住户详细信息\n";
    printSeparator();
    cout << "住户编号： " << resident.residentId << '\n';
    cout << "住户姓名： " << resident.name << '\n';
    cout << "联系电话： " << resident.phone << '\n';
    cout << "联系地址： " << resident.address << '\n';
    cout << "房型信息： " << resident.roomTypeId;
    if (roomType != nullptr) {
        cout << "（" << roomType->typeName << "，"
             << fixed << setprecision(2) << roomType->buildingArea << " 平方米）";
    }
    cout << '\n';
    cout << "预付金额： " << formatMoney(resident.prepaidAmount) << " 元\n";
    cout << "欠费金额： " << formatMoney(resident.arrearsAmount) << " 元\n";
    if (parking != nullptr) {
        cout << "车位信息： " << parking->parkingId << "，"
             << parking->location << "，月费 " << formatMoney(parking->monthlyFee) << " 元\n";
    } else {
        cout << "车位信息： 尚未分配\n";
    }
}

void ResidentManager::listParkingSpaces() const {
    printSeparator();
    cout << padCell("车位编号", 12) << padCell("住户编号", 12) << padCell("住户姓名", 14)
         << padCell("位置", 24) << "月费\n";
    printSeparator();
    for (const ParkingSpace& space : store_.parkingSpaces) {
        const Resident* resident = findResidentById(space.residentId); // 车位所属住户
        cout << padCell(space.parkingId, 12)
             << padCell(space.residentId.empty() ? "空闲" : space.residentId, 12)
             << padCell(resident == nullptr ? "-" : resident->name, 14)
             << padCell(space.location, 24) << formatMoney(space.monthlyFee) << '\n';
    }
}

void ResidentManager::searchParkingByResident() const {
    const string residentId = readLine("请输入住户编号："); // 查询编号
    const Resident* resident = findResidentById(residentId); // 住户信息
    if (resident == nullptr) {
        cout << "未找到该住户。\n";
        return;
    }
    const ParkingSpace* space = findParkingByResidentId(residentId); // 车位信息
    if (space == nullptr) {
        cout << resident->name << " 尚未分配车位。\n";
        return;
    }
    printSeparator();
    cout << "住户：" << resident->name << "（" << resident->residentId << "）\n";
    cout << "车位编号：" << space->parkingId << '\n';
    cout << "车位位置：" << space->location << '\n';
    cout << "每月费用：" << formatMoney(space->monthlyFee) << " 元\n";
}

void ResidentManager::showParkingForResident(const string& residentId) const {
    const Resident* resident = findResidentById(residentId); // 当前住户
    const ParkingSpace* space = findParkingByResidentId(residentId); // 当前住户车位
    if (resident == nullptr) {
        cout << "未找到当前登录住户。\n";
        return;
    }
    if (space == nullptr) {
        cout << resident->name << " 尚未分配车位。\n";
        return;
    }
    printSeparator();
    cout << "住户：" << resident->name << "（" << resident->residentId << "）\n";
    cout << "车位编号：" << space->parkingId << '\n';
    cout << "车位位置：" << space->location << '\n';
    cout << "每月费用：" << formatMoney(space->monthlyFee) << " 元\n";
}

void ResidentManager::addParkingSpace() {
    ParkingSpace space; // 新增加的车位
    space.parkingId = nextParkingId();
    cout << "系统分配新车位编号：" << space.parkingId << '\n';

    const string residentId = readLine("分配住户编号（直接回车表示暂不分配）：", true); // 住户编号
    if (!residentId.empty()) {
        if (findResidentById(residentId) == nullptr) {
            cout << "住户不存在，车位将保持空闲。\n";
        } else if (findParkingByResidentId(residentId) != nullptr) {
            cout << "该住户已有车位，车位将保持空闲。\n";
        } else {
            space.residentId = residentId;
        }
    }
    space.location = readLine("车位位置：");
    space.monthlyFee = readAmount("每月停车费：");
    store_.parkingSpaces.push_back(space);
    store_.saveAllData();
    cout << "车位增加成功，并已保存到文件。\n";
}

void ResidentManager::editParkingSpace() {
    listParkingSpaces();
    const string parkingId = readLine("请输入要修改的车位编号："); // 目标车位编号
    ParkingSpace* target = nullptr; // 找到的车位指针
    for (ParkingSpace& space : store_.parkingSpaces) {
        if (space.parkingId == parkingId) {
            target = &space;
            break;
        }
    }
    if (target == nullptr) {
        cout << "未找到该车位。\n";
        return;
    }

    cout << "当前住户：" << (target->residentId.empty() ? "空闲" : target->residentId) << '\n';
    const string newResidentId =
        readLine("新住户编号（回车保持不变，输入 - 表示释放车位）：", true); // 新分配编号
    if (newResidentId == "-") {
        target->residentId.clear();
    } else if (!newResidentId.empty()) {
        if (findResidentById(newResidentId) == nullptr) {
            cout << "住户不存在，本次不修改车位分配。\n";
        } else if (newResidentId != target->residentId &&
                   findParkingByResidentId(newResidentId) != nullptr) {
            cout << "该住户已有其他车位，本次不修改车位分配。\n";
        } else {
            target->residentId = newResidentId;
        }
    }

    target->location = readLine("新车位位置：");
    target->monthlyFee = readAmount("新的每月停车费：");
    store_.saveAllData();
    cout << "车位资料修改成功，并已保存到文件。\n";
}

void ResidentManager::deleteParkingSpace() {
    listParkingSpaces();
    const string parkingId = readLine("请输入要删除的车位编号："); // 目标车位编号
    if (!confirmAction("确认删除车位 " + parkingId)) {
        cout << "已取消删除。\n";
        return;
    }
    const size_t oldSize = store_.parkingSpaces.size(); // 删除前数量
    eraseIf(store_.parkingSpaces, [&parkingId](const ParkingSpace& space) {
        return space.parkingId == parkingId;
    });
    if (store_.parkingSpaces.size() == oldSize) {
        cout << "未找到该车位。\n";
        return;
    }
    store_.saveAllData();
    cout << "车位删除成功，并已保存到文件。\n";
}

string ResidentManager::nextResidentId() const {
    int maxNumber = 0; // 当前最大住户序号
    for (const Resident& resident : store_.residents) {
        if (resident.residentId.size() > 1 && resident.residentId[0] == 'R') {
            try {
                maxNumber = max(maxNumber, stoi(resident.residentId.substr(1)));
            } catch (const exception&) {
                // 编号格式异常的记录不影响其他正常记录。
            }
        }
    }
    return makeNumberedId("R", maxNumber + 1);
}

string ResidentManager::nextRoomTypeId() const {
    int maxNumber = 0; // 当前最大房型序号
    for (const RoomType& roomType : store_.roomTypes) {
        if (roomType.roomTypeId.size() > 1 && roomType.roomTypeId[0] == 'T') {
            try {
                maxNumber = max(maxNumber, stoi(roomType.roomTypeId.substr(1)));
            } catch (const exception&) {
                // 忽略格式异常编号。
            }
        }
    }
    return makeNumberedId("T", maxNumber + 1);
}

string ResidentManager::nextParkingId() const {
    int maxNumber = 0; // 当前最大车位序号
    for (const ParkingSpace& space : store_.parkingSpaces) {
        if (space.parkingId.size() > 1 && space.parkingId[0] == 'P') {
            try {
                maxNumber = max(maxNumber, stoi(space.parkingId.substr(1)));
            } catch (const exception&) {
                // 忽略格式异常编号。
            }
        }
    }
    return makeNumberedId("P", maxNumber + 1);
}