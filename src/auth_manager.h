#pragma once

#include "data_store.h"

#include <string>

// ============================================================
// 登录与权限模块
// 作用：验证账号密码、保存当前登录账号、提供角色判断。
// ============================================================

class AuthManager {
public:
    // 构造函数。
    // 参数 store：系统共享数据仓库。
    explicit AuthManager(DataStore& store);

    // 尝试登录。
    // 参数 loginName：登录账号。
    // 参数 password：登录密码。
    // 返回值：账号和密码都正确时返回 true。
    bool login(const std::string& loginName, const std::string& password);

    // 退出当前账号。
    void logout();

    // 获取当前登录账号。
    // 返回值：已登录时返回只读账号指针；未登录返回 nullptr。
    const Account* currentAccount() const;

    // 判断当前登录账号是否管理员。
    // 返回值：管理员返回 true。
    bool isAdmin() const;

    // 修改当前账号密码。
    // 参数 oldPassword：旧密码。
    // 参数 newPassword：新密码。
    // 返回值：修改成功返回 true。
    bool changePassword(const std::string& oldPassword, const std::string& newPassword);

private:
    DataStore& store_;              // 数据仓库引用
    std::string currentLoginName_;  // 当前登录账号名；空字符串表示未登录
};