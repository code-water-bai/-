#include "report_manager.h"

#include "input_utils.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <map>
#include <vector>

using namespace std;

ReportManager::ReportManager(DataStore& store)
    : store_(store) {
}

void ReportManager::showSummary() const {
    double totalPrepaid = 0.0; // 全部住户预付款合计
    double totalArrears = 0.0; // 全部住户欠费合计
    int arrearsResidents = 0;  // 有欠费的住户数量
    for (const Resident& resident : store_.residents) {
        totalPrepaid += resident.prepaidAmount;
        totalArrears += resident.arrearsAmount;
        if (resident.arrearsAmount > 0) {
            ++arrearsResidents;
        }
    }

    int occupiedParking = 0; // 已分配车位数
    for (const ParkingSpace& space : store_.parkingSpaces) {
        if (!space.residentId.empty()) {
            ++occupiedParking;
        }
    }

    printSeparator(78, '=');
    cout << "小区物业管理系统综合统计\n";
    printSeparator(78, '=');
    cout << "小区名称        ：" << store_.community.name << '\n';
    cout << "楼宇总数        ：" << store_.community.buildingCount << " 栋\n";
    cout << "房型种类        ：" << store_.roomTypes.size() << " 种\n";
    cout << "住户总数        ：" << store_.residents.size() << " 人\n";
    cout << "登录账号总数    ：" << store_.accounts.size() << " 个\n";
    cout << "车位总数        ：" << store_.parkingSpaces.size() << " 个\n";
    cout << "已分配车位      ：" << occupiedParking << " 个\n";
    cout << "预付款合计      ：" << formatMoney(totalPrepaid) << " 元\n";
    cout << "欠费合计        ：" << formatMoney(totalArrears) << " 元\n";
    cout << "欠费住户数量    ：" << arrearsResidents << " 人\n";
    if (!store_.residents.empty()) {
        const double averageArrears = totalArrears / static_cast<double>(store_.residents.size()); // 人均欠费
        cout << "人均欠费        ：" << formatMoney(averageArrears) << " 元\n";
    }
    cout << "报修记录数量    ：" << store_.repairs.size() << " 条\n";
    cout << "投诉记录数量    ：" << store_.complaints.size() << " 条\n";
    printSeparator(78, '=');
}

void ReportManager::showRoomTypeStatistics() const {
    // map 以房型编号为键、住户数量为值。遍历 120 名住户一次即可完成计数，
    // 时间复杂度 O(n log m)，其中 n 为住户数，m 为房型种类数（本题 m 很小）。
    map<string, int> residentCount; // 各房型的住户数量
    for (const Resident& resident : store_.residents) {
        ++residentCount[resident.roomTypeId];
    }

    printSeparator();
    cout << "房型种类与入住统计\n";
    printSeparator();
    cout << padCell("房型编号", 12) << padCell("房型名称", 22)
         << padCell("建筑面积", 22) << "住户数量\n";
    printSeparator();
    for (const RoomType& roomType : store_.roomTypes) {
        const auto found = residentCount.find(roomType.roomTypeId); // 查找该房型计数
        const int count = found == residentCount.end() ? 0 : found->second; // 住户数量
        cout << padCell(roomType.roomTypeId, 12) << padCell(roomType.typeName, 22)
             << padCell(formatMoney(roomType.buildingArea) + " 平方米", 22) << count << " 人\n";
    }
    cout << "小区共有 " << store_.roomTypes.size() << " 种房型。\n";
}

void ReportManager::queryArrears() const {
    const double minimum = readAmount("请输入最低欠费金额（输入 0 查询全部欠费住户）："); // 查询下限
    printSeparator();
    cout << "欠费查询报表（欠费金额 >= " << formatMoney(minimum) << " 元）\n";
    printSeparator();
    cout << padCell("编号", 10) << padCell("姓名", 14) << padCell("电话", 17)
         << padCell("地址", 30) << "欠费金额\n";
    printSeparator();

    int count = 0;       // 匹配住户数
    double sum = 0.0;    // 匹配住户欠费合计
    for (const Resident& resident : store_.residents) {
        if (resident.arrearsAmount > 0 &&
            resident.arrearsAmount >= minimum) {
            cout << padCell(resident.residentId, 10) << padCell(resident.name, 14)
                 << padCell(resident.phone, 17) << padCell(resident.address, 30)
                 << formatMoney(resident.arrearsAmount) << '\n';
            ++count;
            sum += resident.arrearsAmount;
        }
    }
    cout << "共 " << count << " 名住户，欠费合计 " << formatMoney(sum) << " 元。\n";
}

void ReportManager::showArrearsRanking() const {
    // 只把有欠费的住户复制到临时 vector，避免修改原始数据顺序。
    vector<Resident> arrearsList; // 待排序的欠费住户
    for (const Resident& resident : store_.residents) {
        if (resident.arrearsAmount > 0) {
            arrearsList.push_back(resident);
        }
    }

    // std::sort 是高效的比较排序，平均时间复杂度 O(n log n)。
    // 欠费高的排在前面；金额相同时按住户编号排序，使结果稳定。
    sort(arrearsList.begin(), arrearsList.end(), [](const Resident& left, const Resident& right) {
        if (left.arrearsAmount != right.arrearsAmount) {
            return left.arrearsAmount > right.arrearsAmount;
        }
        return left.residentId < right.residentId;
    });

    printSeparator();
    cout << "住户欠费金额排行（从高到低）\n";
    printSeparator();
    cout << padCell("排名", 8) << padCell("编号", 10) << padCell("姓名", 14)
         << padCell("电话", 17) << padCell("地址", 30) << "欠费金额\n";
    printSeparator();
    int rank = 1; // 排行序号
    for (const Resident& resident : arrearsList) {
        cout << padCell(to_string(rank), 8) << padCell(resident.residentId, 10)
             << padCell(resident.name, 14) << padCell(resident.phone, 17)
             << padCell(resident.address, 30) << formatMoney(resident.arrearsAmount) << '\n';
        ++rank;
    }
    cout << "共有 " << arrearsList.size() << " 名欠费住户。\n";
}