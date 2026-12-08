#include "fee_manager.h"

#include "input_utils.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>

using namespace std;

namespace {
// 询问是否确认收费，避免管理员误操作。
bool confirmCharge() {
    const string answer = readLine("确认执行收费操作？（输入 y 确认）：", true); // 用户回答
    return answer == "y" || answer == "Y";
}
} // namespace

FeeManager::FeeManager(DataStore& store)
    : store_(store) {
}

void FeeManager::showFeeItems() const {
    printSeparator();
    cout << "物业收费项目\n";
    printSeparator();
    cout << padCell("项目编号", 12) << padCell("收费名称", 26) << padCell("金额", 14)
         << padCell("收费单位", 18) << "收费周期\n";
    printSeparator();
    for (const FeeItem& item : store_.feeItems) {
        cout << padCell(item.feeId, 12) << padCell(item.name, 26)
             << padCell(formatMoney(item.amount), 14) << padCell(item.unit, 18)
             << item.cycle << '\n';
    }
    cout << "共 " << store_.feeItems.size() << " 个收费项目。\n";
}

void FeeManager::addFeeItem() {
    FeeItem item; // 新收费项目
    item.feeId = nextFeeId();
    cout << "系统分配新收费项目编号：" << item.feeId << '\n';
    item.name = readLine("收费名称：");
    item.amount = readAmount("收费金额：");
    item.unit = readLine("收费单位（例如 元/月）：");
    item.cycle = readLine("收费周期（例如 每月）：");
    store_.feeItems.push_back(item);
    store_.saveAllData();
    cout << "收费项目增加成功，并已保存到文件。\n";
}

void FeeManager::editFeeItem() {
    showFeeItems();
    const string feeId = readLine("请输入要修改的项目编号："); // 目标项目编号
    for (FeeItem& item : store_.feeItems) {
        if (item.feeId == feeId) {
            item.name = readLine("新收费名称：");
            item.amount = readAmount("新收费金额：");
            item.unit = readLine("新收费单位：");
            item.cycle = readLine("新收费周期：");
            store_.saveAllData();
            cout << "收费项目修改成功，并已保存到文件。\n";
            return;
        }
    }
    cout << "未找到该收费项目。\n";
}

void FeeManager::deleteFeeItem() {
    showFeeItems();
    const string feeId = readLine("请输入要删除的项目编号："); // 目标项目编号
    const size_t oldSize = store_.feeItems.size(); // 删除前数量
    store_.feeItems.erase(remove_if(store_.feeItems.begin(), store_.feeItems.end(),
                                    [&feeId](const FeeItem& item) {
                                        return item.feeId == feeId;
                                    }),
                          store_.feeItems.end());
    if (store_.feeItems.size() == oldSize) {
        cout << "未找到该收费项目。\n";
        return;
    }
    store_.saveAllData();
    cout << "收费项目删除成功，并已保存到文件。\n";
}

void FeeManager::showResidentFeeStatus(const string& residentId) const {
    const Resident* resident = nullptr; // 当前查找的住户
    for (const Resident& item : store_.residents) {
        if (item.residentId == residentId) {
            resident = &item;
            break;
        }
    }
    if (resident == nullptr) {
        cout << "未找到该住户。\n";
        return;
    }

    printSeparator();
    cout << "住户：" << resident->name << "（" << resident->residentId << "）\n";
    cout << "预付款余额：" << formatMoney(resident->prepaidAmount) << " 元\n";
    cout << "欠费金额  ：" << formatMoney(resident->arrearsAmount) << " 元\n";
    if (resident->arrearsAmount > 0) {
        cout << "缴费提醒：当前仍有欠费，请及时缴纳。\n";
    } else {
        cout << "缴费状态：目前没有欠费。\n";
    }
    printSeparator();
}

void FeeManager::chargeResident() {
    const string residentId = readLine("请输入住户编号："); // 被收费住户
    const string feeId = readLine("请输入收费项目编号：");      // 收费项目
    Resident* resident = findResident(residentId);                // 目标住户
    const FeeItem* item = findFeeItem(feeId);                     // 收费项目

    if (resident == nullptr) {
        cout << "未找到该住户。\n";
        return;
    }
    if (item == nullptr) {
        cout << "未找到该收费项目。\n";
        return;
    }

    cout << "将向 " << resident->name << " 收取“" << item->name << "” "
         << formatMoney(item->amount) << " 元。\n";
    if (!confirmCharge()) {
        cout << "已取消收费。\n";
        return;
    }

    // 计算规则：先从预付款中扣除；预付款不足时，余额转为欠费。
    if (resident->prepaidAmount >= item->amount) {
        resident->prepaidAmount -= item->amount;
        cout << "已从预付款中扣除 " << formatMoney(item->amount) << " 元。\n";
    } else {
        const double unpaid = item->amount - resident->prepaidAmount; // 预付款不足部分
        cout << "预付款抵扣 " << formatMoney(resident->prepaidAmount) << " 元，"
             << "新增欠费 " << formatMoney(unpaid) << " 元。\n";
        resident->prepaidAmount = 0;
        resident->arrearsAmount += unpaid;
    }

    store_.saveAllData();
    showResidentFeeStatus(residentId);
}

void FeeManager::rechargeResident(const string& residentId) {
    Resident* resident = findResident(residentId); // 目标住户
    if (resident == nullptr) {
        cout << "未找到该住户。\n";
        return;
    }
    const double amount = readAmount("请输入充值金额："); // 本次充值金额
    resident->prepaidAmount += amount;
    store_.saveAllData();
    cout << "充值成功，当前预付款余额为 " << formatMoney(resident->prepaidAmount) << " 元。\n";
}

void FeeManager::payArrears(const string& residentId) {
    Resident* resident = findResident(residentId); // 目标住户
    if (resident == nullptr) {
        cout << "未找到该住户。\n";
        return;
    }
    if (resident->arrearsAmount <= 0) {
        cout << "当前没有欠费，无需缴纳。\n";
        return;
    }

    cout << "当前欠费：" << formatMoney(resident->arrearsAmount) << " 元\n";
    const double amount = readAmount("请输入缴纳金额："); // 本次缴纳金额
    if (amount > resident->arrearsAmount) {
        const double overpay = amount - resident->arrearsAmount; // 多缴部分转预付款
        resident->prepaidAmount += overpay;
        resident->arrearsAmount = 0;
        cout << "欠费已全部结清，多缴的 " << formatMoney(overpay)
             << " 元已转入预付款。\n";
    } else {
        resident->arrearsAmount -= amount;
        cout << "缴费成功，剩余欠费 " << formatMoney(resident->arrearsAmount) << " 元。\n";
    }
    store_.saveAllData();
}

Resident* FeeManager::findResident(const string& residentId) {
    for (Resident& resident : store_.residents) {
        if (resident.residentId == residentId) {
            return &resident;
        }
    }
    return nullptr;
}

const FeeItem* FeeManager::findFeeItem(const string& feeId) const {
    for (const FeeItem& item : store_.feeItems) {
        if (item.feeId == feeId) {
            return &item;
        }
    }
    return nullptr;
}

string FeeManager::nextFeeId() const {
    int maxNumber = 0; // 当前最大项目序号
    for (const FeeItem& item : store_.feeItems) {
        if (item.feeId.size() > 1 && item.feeId[0] == 'F') {
            try {
                maxNumber = max(maxNumber, stoi(item.feeId.substr(1)));
            } catch (const exception&) {
                // 忽略格式异常的项目编号。
            }
        }
    }
    ostringstream output; // 编号拼接流
    output << 'F' << setw(3) << setfill('0') << maxNumber + 1;
    return output.str();
}