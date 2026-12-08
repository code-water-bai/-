#pragma once

#include "data_store.h"

#include <string>

// ============================================================
// 物业收费管理模块
// 作用：维护收费项目和收费周期，并完成下发收费、预付款充值、欠费缴纳等计算。
// 对应任务书中的“住户物业收费管理”。
// ============================================================

class FeeManager {
public:
    // 构造函数。
    // 参数 store：系统共享数据仓库。
    explicit FeeManager(DataStore& store);

    // 显示全部收费项目。
    void showFeeItems() const;

    // 增加收费项目。
    void addFeeItem();

    // 修改收费项目。
    void editFeeItem();

    // 删除收费项目。
    void deleteFeeItem();

    // 显示某住户的预付款和欠费情况。
    // 参数 residentId：住户编号。
    void showResidentFeeStatus(const std::string& residentId) const;

   // ===== 改造核心 =====
    // 原：管理员下发收费并即时扣费
    // 改：管理员下发收费，生成待缴账单，不扣预付款
    void chargeResident();

    // 新增：住户查看自己的待缴账单
    void showResidentBills(const std::string& residentId) const;

    // 原：缴纳总欠费
    // 改：按账单编号缴费，支持从预付款抵扣
    void payBill(const std::string& residentId);

    // 住户充值预付款。
    // 参数 residentId：住户编号。
    void rechargeResident(const std::string& residentId);

    // 住户缴纳欠费。
    // 参数 residentId：住户编号。
    void payArrears(const std::string& residentId);

private:
    DataStore& store_; // 数据仓库引用

    // 查找可修改的住户。
    // 参数 residentId：住户编号。
    // 返回值：找到时返回指针，否则返回 nullptr。
    Resident* findResident(const std::string& residentId);

    // 查找收费项目。
    // 参数 feeId：收费项目编号。
    // 返回值：找到时返回只读指针，否则返回 nullptr。
    const FeeItem* findFeeItem(const std::string& feeId) const;

    // 生成下一个收费项目编号。
    std::string nextFeeId() const;
    // 新增：生成下一个账单编号
    std::string nextBillId() const;
    // 新增：根据账单号查找账单
    Bill* findBill(const std::string& billId);
};