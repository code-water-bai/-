#pragma once

#include "data_store.h"

// ============================================================
// 统计与报表模块
// 作用：计算小区总体数据、房型数量、欠费情况，并生成欠费排序报表。
// 对应任务书中的“排序、查找、计算、显示”功能。
// ============================================================

class ReportManager {
public:
    // 构造函数。
    // 参数 store：系统共享数据仓库。
    explicit ReportManager(DataStore& store);

    // 显示小区综合统计信息。
    void showSummary() const;

    // 计算并显示每种房型的住户数量。
    void showRoomTypeStatistics() const;

    // 查询欠费住户；用户可输入最低欠费金额。
    void queryArrears() const;

    // 按欠费金额从高到低显示住户信息。
    void showArrearsRanking() const;

private:
    DataStore& store_; // 数据仓库引用
};