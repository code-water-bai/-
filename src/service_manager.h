#pragma once

#include "data_store.h"

#include <string>

// ============================================================
// 报修与投诉业务模块
// 作用：住户提交报修/投诉，管理员查看报表并填写处理结果。
// 对应任务书中的“住户报修管理、住户投诉管理、显示报修和投诉报表”。
// ============================================================

class ServiceManager {
public:
    // 构造函数。
    // 参数 store：系统共享数据仓库。
    explicit ServiceManager(DataStore& store);

    // 为指定住户新增一条报修记录。
    // 参数 residentId：提交报修的住户编号。
    void addRepair(const std::string& residentId);

    // 为指定住户新增一条投诉记录。
    // 参数 residentId：提交投诉的住户编号。
    void addComplaint(const std::string& residentId);

    // 显示指定住户的报修记录。
    // 参数 residentId：住户编号。
    void listRepairsForResident(const std::string& residentId) const;

    // 显示指定住户的投诉记录。
    // 参数 residentId：住户编号。
    void listComplaintsForResident(const std::string& residentId) const;

    // 显示所有住户的报修报表。
    void listAllRepairs() const;

    // 显示所有住户的投诉报表。
    void listAllComplaints() const;

    // 管理员处理报修单。
    void processRepair();

    // 管理员处理投诉单。
    void processComplaint();

private:
    DataStore& store_; // 数据仓库引用

    // 根据住户编号查找姓名，找不到时返回“未知住户”。
    std::string residentName(const std::string& residentId) const;

    // 生成下一个报修编号。
    int nextRepairId() const;

    // 生成下一个投诉编号。
    int nextComplaintId() const;

    // 让管理员选择新的报修处理状态。
    std::string chooseStatus() const;

    // 让管理员选择新的投诉处理状态（与报修流程相互独立）。
    std::string chooseComplaintStatus() const;
};