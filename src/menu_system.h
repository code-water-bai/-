#pragma once

#include "auth_manager.h"
#include "data_store.h"
#include "fee_manager.h"
#include "report_manager.h"
#include "resident_manager.h"
#include "service_manager.h"

// ============================================================
// 菜单与界面模块
// 作用：组织所有业务模块，提供登录界面、管理员菜单和普通住户菜单。
// 设计思路：菜单只负责接收用户选择并调用对应模块，不直接实现业务算法。
// ============================================================

class MenuSystem {
public:
    // 构造函数。
    // 参数 store：系统共享数据仓库。
    explicit MenuSystem(DataStore& store);

    // 启动系统主循环。
    void run();

private:
    DataStore& store_;                  // 数据仓库引用
    AuthManager authManager_;           // 登录管理对象
    ResidentManager residentManager_;   // 小区/住户/车位管理对象
    ServiceManager serviceManager_;     // 报修/投诉管理对象
    FeeManager feeManager_;              // 收费管理对象
    ReportManager reportManager_;        // 统计报表对象

    // 显示登录页并完成一次登录。
    // 返回值：1 表示登录成功，0 表示登录失败，-1 表示用户选择退出程序。
    int loginProcess();

    // 显示管理员菜单。
    void adminMenu();

    // 显示普通住户菜单。
    // 参数 residentId：当前登录住户编号。
    void residentMenu(const std::string& residentId);

    // 管理员子菜单。
    void communityMenu();
    void roomTypeMenu();
    void residentDataMenu();
    void parkingAdminMenu();
    void repairAdminMenu();
    void complaintAdminMenu();
    void feeAdminMenu();
    void reportMenu();

    // 普通住户子菜单。
    void repairResidentMenu(const std::string& residentId);
    void complaintResidentMenu(const std::string& residentId);
    void feeResidentMenu(const std::string& residentId);

    // 修改当前登录账号的密码。
    void changeOwnPassword();
};