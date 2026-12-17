#pragma once

#include <string>

// ============================================================
// 数据模型模块
// 作用：集中定义系统所有实体，避免各个模块重复定义数据结构。
// 设计思路：一个结构体只描述一类真实对象，字段名称直接对应任务书要求。
// ============================================================

// 系统角色：管理员拥有维护权限，普通住户只能操作自己的业务。
enum class UserRole {
    Admin,     // 超级管理员
    Resident   // 普通住户
};

// 将角色转换成便于写入文件的字符串。
// 参数 role：待转换的角色。
// 返回值：ADMIN 或 RESIDENT。
inline std::string userRoleToString(UserRole role) {
    return role == UserRole::Admin ? "ADMIN" : "RESIDENT";
}

// 将文件中的角色字符串转换成枚举。
// 参数 text：文件里保存的角色文字。
// 返回值：ADMIN 对应管理员，其余值都按普通住户处理。
inline UserRole userRoleFromString(const std::string& text) {
    return text == "ADMIN" ? UserRole::Admin : UserRole::Resident;
}

// 小区基本资料。
struct Community {
    std::string name;         // 小区名称
    int buildingCount = 0;   // 楼宇总数
    std::string address;      // 小区地址
    double totalArea = 0.0;  // 小区总建筑面积（平方米）
};

// 房型资料。
struct RoomType {
    std::string roomTypeId;   // 房型编号，例如 T01
    std::string typeName;     // 房型名称，例如 两室一厅
    double buildingArea = 0;  // 单套建筑面积（平方米）
};

// 住户资料。
struct Resident {
    std::string residentId;       // 住户编号，例如 R001
    std::string name;             // 住户姓名
    std::string phone;            // 联系电话
    std::string address;          // 联系地址
    std::string roomTypeId;       // 所属房型编号，用于统计房型数量
    double prepaidAmount = 0;     // 预付款余额
    double arrearsAmount = 0;     // 欠费金额
};

// 登录账号。管理员和住户共用登录流程，但角色权限不同。
struct Account {
    std::string loginName;   // 登录账号
    std::string password;    // 登录密码（课程设计演示系统采用明文存储，便于理解）
    UserRole role = UserRole::Resident; // 账号角色
    std::string residentId;  // 关联的住户编号；管理员此字段可以为空
};

// 住户报修记录。
struct RepairRecord {
    int repairId = 0;              // 报修单编号
    std::string residentId;        // 提交报修的住户编号
    std::string submitDate;        // 报修日期，例如 2026-12-07
    std::string description;       // 报修内容
    std::string status;            // 处理状态：已受理待派单/已派单师傅上门中/现场维修处理中/维修完成待确认/已结案
    std::string reply;             // 管理员处理说明
    // 报修流程各节点时间，精确到秒（YYYY-MM-DD HH:MM:SS）；未到达该节点时为空。
    std::string acceptTime;        // 受理时间
    std::string assignTime;        // 派单时间
    std::string onSiteTime;        // 上门时间
    std::string finishTime;        // 维修完成时间
    std::string closeTime;         // 结案时间
};

// 住户投诉记录。
struct ComplaintRecord {
    int complaintId = 0;           // 投诉单编号
    std::string residentId;        // 提交投诉的住户编号
    std::string submitDate;        // 投诉日期
    std::string description;       // 投诉内容
    std::string status;            // 处理状态：已受理待跟进/已分派专人核实/核实中待反馈/处理完成待确认/已结案
    std::string reply;             // 管理员回复
    // 投诉流程各节点时间，精确到秒（YYYY-MM-DD HH:MM:SS）；未到达该节点时为空。
    std::string acceptTime;        // 受理时间
    std::string assignTime;        // 分派专人时间
    std::string verifyTime;        // 核实中时间
    std::string resolveTime;       // 处理完成时间
    std::string closeTime;         // 结案时间
};

// 停车位资料。
struct ParkingSpace {
    std::string parkingId;          // 车位编号，例如 P001
    std::string residentId;         // 使用该车位的住户编号；空字符串表示空闲
    std::string location;           // 车位位置，例如 地下一层 A 区
    double monthlyFee = 0;          // 每月停车费
};

// 物业收费项目资料。
struct FeeItem {
    std::string feeId;        // 收费项目编号
    std::string name;         // 收费名称
    double amount = 0;        // 收费金额
    std::string unit;         // 收费单位：元/月、元/次等
    std::string cycle;        // 收费周期：每月、每季度、每年等
};

// 住户关联概况：把车位、账单、报修、投诉的统计结果聚合在一起，
// 供前端住户档案页一次性展示，避免多次请求接口。
struct ResidentOverview {
    std::string parkingId;        // 车位编号，未分配时为空
    std::string parkingLocation;  // 车位位置
    double parkingMonthlyFee = 0; // 车位月费
    int pendingBills = 0;         // 待缴账单数
    double pendingBillAmount = 0; // 待缴账单金额
    int repairs = 0;              // 报修总数
    int openRepairs = 0;          // 未完成报修数
    int complaints = 0;           // 投诉总数
    int openComplaints = 0;       // 未完成投诉数
};

// 待缴账单：管理员下发收费项目后生成，住户按账单缴费。
struct Bill {
    std::string billId;        // 账单编号，例如 B001
    std::string residentId;    // 应缴住户编号
    std::string feeItemId;     // 来源收费项目编号
    std::string feeName;       // 收费项目名称（冗余保存，避免项目删除后账单失去名称）
    double amount = 0;         // 账单金额；部分缴费后改为剩余未缴金额
    std::string generateDate;  // 账单生成日期
    std::string status;        // 状态：待缴费/已缴费
    std::string payDate;       // 缴费日期；未缴费时为空
};