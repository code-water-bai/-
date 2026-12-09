#pragma once

#include "models.h"

#include <string>
#include <vector>

// ============================================================
// 数据存储模块
// 作用：集中保存所有实体，并负责文本文件的读取、写入和初始化。
// 设计思路：其他模块只操作 DataStore 中的 vector，不直接处理文件格式。
// 这样文件格式变化时，只需要修改本模块。
// ============================================================

class DataStore {
public:
    // 构造函数。
    // 参数 dataDirectory：数据文件所在目录，默认是程序工作目录下的 data。
    explicit DataStore(std::string dataDirectory = "data");

    // 初始化数据和目录。
    // 返回值：初始化成功返回 true；目录创建失败返回 false。
    bool initialize();

    // 将所有内存数据写回文件。
    void saveAllData() const;

    // 小区资料只有一条，因此直接使用普通结构体保存。
    Community community;

    // 系统各实体集合。使用 vector 可以方便地增加、删除和遍历记录。
    std::vector<RoomType> roomTypes;             // 房型列表
    std::vector<Resident> residents;             // 住户列表
    std::vector<Account> accounts;               // 登录账号列表
    std::vector<RepairRecord> repairs;           // 报修记录列表
    std::vector<ComplaintRecord> complaints;     // 投诉记录列表
    std::vector<ParkingSpace> parkingSpaces;     // 车位列表
    std::vector<FeeItem> feeItems;               // 物业收费项目列表
    std::vector<Bill> bills;                     // 待缴账单列表

private:
    std::string dataDirectory_; // 数据目录路径

    // 拼出指定数据文件的完整路径。
    // 参数 fileName：例如 residents.txt。
    // 返回值：完整文件路径。
    std::string filePath(const std::string& fileName) const;

    // 按竖线拆分一行文本，并保留空字段。
    // 参数 line：文件中的一行。
    // 返回值：拆分后的字段列表。
    static std::vector<std::string> splitLine(const std::string& line);

    // 将文本处理成可安全写入单行文件的字段。
    // 参数 text：原始字段。
    // 返回值：去掉竖线和换行后的字段。
    static std::string cleanField(const std::string& text);

    // 生成首次运行所需的演示数据，包括 120 名住户，满足总人数大于 100 的要求。
    void seedSampleData();

    // 创建管理员和全部住户的默认登录账号。
    void createDefaultAccounts();

    // 各实体独立的加载函数，便于定位某一个文件的问题。
    void loadCommunity();
    void loadRoomTypes();
    void loadResidents();
    void loadAccounts();
    void loadRepairs();
    void loadComplaints();
    void loadParkingSpaces();
    void loadFeeItems();
    void loadBills();

    // 各实体独立的保存函数，使文件格式一目了然。
    void saveCommunity() const;
    void saveRoomTypes() const;
    void saveResidents() const;
    void saveAccounts() const;
    void saveRepairs() const;
    void saveComplaints() const;
    void saveParkingSpaces() const;
    void saveFeeItems() const;
    void saveBills() const;
};