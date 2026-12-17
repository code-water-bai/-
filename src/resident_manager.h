#pragma once

#include "data_store.h"

#include <string>

// ============================================================
// 小区资料与住户资料管理模块
// 作用：维护小区、房型、住户和车位信息，并实现查找与基本计算。
// 对应任务书中的“小区资料、房型资料、住户资料、停车车位管理”。
// ============================================================

class ResidentManager {
public:
    // 构造函数。
    // 参数 store：系统共享数据仓库。
    explicit ResidentManager(DataStore& store);

    // 显示小区基本资料。
    void showCommunityInfo() const;

    // 修改小区基本资料并保存。
    void editCommunityInfo();

    // 根据编号查找住户。
    // 参数 residentId：住户编号。
    // 返回值：找到时返回只读指针，否则返回 nullptr。
    const Resident* findResidentById(const std::string& residentId) const;

    // 根据编号查找可修改的住户对象。
    // 参数 residentId：住户编号。
    // 返回值：找到时返回指针，否则返回 nullptr。
    Resident* findResidentByIdMutable(const std::string& residentId);

    // 根据住户编号查找车位。
    // 参数 residentId：住户编号。
    // 返回值：找到时返回只读车位指针，否则返回 nullptr。
    const ParkingSpace* findParkingByResidentId(const std::string& residentId) const;

    // 显示全部房型。
    void listRoomTypes() const;

    // 增加房型。
    void addRoomType();

    // 修改房型。
    void editRoomType();

    // 删除房型；已有住户使用该房型时不允许删除。
    void deleteRoomType();

    // 显示住户列表。
    void listResidents() const;

    // 按编号或姓名查找住户并显示结果。
    void searchResidents() const;

    // 增加住户，同时自动创建登录账号。
    void addResident();

    // 修改住户基本资料和费用余额。
    void editResident();

    // 允许当前住户修改自己的姓名、电话和地址，不允许自行修改费用。
    // 参数 residentId：当前登录住户编号。
    void editOwnProfile(const std::string& residentId);

    // 删除住户，并清理其账号、报修、投诉和车位关联。
    void deleteResident();

    // 以纵向字段形式显示一名住户的完整信息。
    // 参数 resident：待显示的住户。
    void showResidentInfo(const Resident& resident) const;

    // 显示全部车位。
    void listParkingSpaces() const;

    // 按住户编号查询车位。
    void searchParkingByResident() const;

    // 显示指定住户自己的车位信息。
    // 参数 residentId：住户编号。
    void showParkingForResident(const std::string& residentId) const;

    // 增加车位。
    void addParkingSpace();

    // 修改车位分配、位置和费用。
    void editParkingSpace();

    // 删除车位。
    void deleteParkingSpace();

private:
    DataStore& store_; // 数据仓库引用

    // 查找房型。
    // 参数 roomTypeId：房型编号。
    // 返回值：找到时返回只读指针，否则返回 nullptr。
    const RoomType* findRoomTypeById(const std::string& roomTypeId) const;

    // 判断房型编号是否存在。
    bool roomTypeExists(const std::string& roomTypeId) const;

    // 生成下一个住户编号。
    std::string nextResidentId() const;

    // 生成下一个房型编号。
    std::string nextRoomTypeId() const;

    // 生成下一个车位编号。
    std::string nextParkingId() const;
};

// 按住户编号聚合其关联概况（车位、待缴账单、报修、投诉）。
// 参数 store：共享数据仓库；residentId：待统计的住户编号。
// 返回值：统计结果；住户不存在时返回全零结构。
ResidentOverview buildResidentOverview(const DataStore& store, const std::string& residentId);