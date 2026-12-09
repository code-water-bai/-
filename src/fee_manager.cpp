#include "fee_manager.h"

#include "input_utils.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <cmath>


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

    cout << "将为 " << resident->name << " 生成“" << item->name
         << "”账单，金额 " << formatMoney(item->amount) << " 元。\n";
    if (!confirmCharge()) {
        cout << "已取消生成账单。\n";
        return;
    }

  // 生成一笔待缴账单
    Bill bill;
    bill.billId = nextBillId();
    bill.residentId = residentId;
    bill.feeItemId = item->feeId;
    bill.feeName = item->name;
    bill.amount = item->amount;
    bill.generateDate = getCurrentDate(); // 复用工具函数，没有就写死日期逻辑
    bill.status = "待缴费";
    bill.payDate = "";

    store_.bills.push_back(bill);

    // 兼容原有总欠费字段，保证showResidentFeeStatus仍可用
    resident->arrearsAmount += item->amount;

    store_.saveAllData();
    cout << "账单生成成功，账单号：" << bill.billId << "\n";
    showResidentFeeStatus(residentId);
}

void FeeManager::showResidentBills(const string& residentId) const {
    printSeparator();
    cout << "我的待缴账单\n";
    printSeparator();
    cout << padCell("账单号", 12) << padCell("收费项目", 26)
         << padCell("金额", 14) << padCell("生成日期", 14) << "状态\n";
    printSeparator();

    int count = 0;
    for (const Bill& b : store_.bills) {
        if (b.residentId == residentId && b.status == "待缴费") {
            cout << padCell(b.billId, 12) << padCell(b.feeName, 26)
                 << padCell(formatMoney(b.amount), 14)
                 << padCell(b.generateDate, 14) << b.status << '\n';
            ++count;
        }
    }
    if (count == 0) {
        cout << "暂无待缴账单。\n";
    }
}

void FeeManager::payBill(const string& residentId) {
    Resident* resident = findResident(residentId);
    if (resident == nullptr) {
        cout << "未找到该住户。\n";
        return;
    }

    showResidentBills(residentId);
    const string billId = readLine("请输入要缴纳的账单号：");
    Bill* bill = findBill(billId);

    if (bill == nullptr || bill->residentId != residentId) {
        cout << "未找到对应账单。\n";
        return;
    }
    if (bill->status == "已缴费") {
        cout << "该账单已缴纳，无需重复缴费。\n";
        return;
    }

    cout << "账单金额：" << formatMoney(bill->amount) << " 元\n";
    cout << "当前预付款余额：" << formatMoney(resident->prepaidAmount) << " 元\n";

    // 缴费规则：优先从预付款扣，不足则提示需补缴；也可扩展为现金缴费
    if (resident->prepaidAmount >= bill->amount) {
        resident->prepaidAmount -= bill->amount;
        cout << "已从预付款全额抵扣。\n";
    } else {
        // 这里可以改成：差额需现金缴纳，或者部分抵扣+剩余继续欠费
        // 示例：预付款全扣，剩余仍记欠费
        double unpaid = bill->amount - resident->prepaidAmount;
        cout << "预付款抵扣 " << formatMoney(resident->prepaidAmount)
             << " 元，剩余 " << formatMoney(unpaid) << " 元计入欠费。\n";
        resident->prepaidAmount = 0;
        // 总欠费字段同步更新（因为账单本身就是待缴，这里只调整冗余字段）
        resident->arrearsAmount -= (bill->amount - unpaid);
        bill->amount = unpaid; // 账单金额改为剩余未缴
        store_.saveAllData();
        return;
    }

    // 标记账单已缴
    bill->status = "已缴费";
    bill->payDate = getCurrentDate();

    // 同步减少总欠费冗余字段
    resident->arrearsAmount -= bill->amount;

    store_.saveAllData();
    cout << "缴费成功。\n";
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
    Resident* resident = findResident(residentId);
    if (resident == nullptr) {
        cout << "未找到该住户。\n";
        return;
    }

    // ========== 修复 Bug3：浮点数精度拦截，小于0.01元视为无欠费 ==========
    if (fabs(resident->arrearsAmount) < 0.01) {
        cout << "当前没有欠费，无需缴纳。\n";
        return;
    }

    cout << "当前欠费：" << formatMoney(resident->arrearsAmount) << " 元\n";
    cout << "当前预付款余额：" << formatMoney(resident->prepaidAmount) << " 元\n";

    // ========== 修复 Bug2：优先从预付款抵扣欠费，预付款对应变动 ==========
    if (resident->prepaidAmount >= resident->arrearsAmount) {
        // 预付款足够：全额抵扣欠费
        resident->prepaidAmount -= resident->arrearsAmount;
        resident->arrearsAmount = 0;
        cout << "已从预付款全额抵扣，欠费已全部结清。\n";
    } else {
        // 预付款不足：扣光预付款，剩余欠费继续保留
        double deductAmount = resident->prepaidAmount;
        resident->arrearsAmount -= deductAmount;
        resident->prepaidAmount = 0;
        cout << "预付款抵扣 " << formatMoney(deductAmount) << " 元，剩余欠费 "
             << formatMoney(resident->arrearsAmount) << " 元。\n";
    }

    store_.saveAllData();
    showResidentFeeStatus(residentId);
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

string FeeManager::nextBillId() const {
    int maxNum = 0;
    for (const Bill& b : store_.bills) {
        if (b.billId.size() > 1 && b.billId[0] == 'B') {
            try {
                maxNum = max(maxNum, stoi(b.billId.substr(1)));
            } catch (...) {}
        }
    }
    ostringstream oss;
    oss << 'B' << setw(3) << setfill('0') << maxNum + 1;
    return oss.str();
}

Bill* FeeManager::findBill(const string& billId) {
    for (Bill& b : store_.bills) {
        if (b.billId == billId) {
            return &b;
        }
    }
    return nullptr;
}
