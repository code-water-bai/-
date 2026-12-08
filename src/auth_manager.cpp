#include "auth_manager.h"

using namespace std;

AuthManager::AuthManager(DataStore& store)
    : store_(store) {
}

bool AuthManager::login(const string& loginName, const string& password) {
    // 线性查找账号。账号总数约 121 个，线性查找完全足够且实现直观。
    for (const Account& account : store_.accounts) {
        if (account.loginName == loginName && account.password == password) {
            currentLoginName_ = loginName;
            return true;
        }
    }
    return false;
}

void AuthManager::logout() {
    currentLoginName_.clear();
}

const Account* AuthManager::currentAccount() const {
    if (currentLoginName_.empty()) {
        return nullptr;
    }
    for (const Account& account : store_.accounts) {
        if (account.loginName == currentLoginName_) {
            return &account;
        }
    }
    return nullptr;
}

bool AuthManager::isAdmin() const {
    const Account* account = currentAccount(); // 当前账号
    return account != nullptr && account->role == UserRole::Admin;
}

bool AuthManager::changePassword(const string& oldPassword, const string& newPassword) {
    for (Account& account : store_.accounts) {
        if (account.loginName == currentLoginName_) {
            if (account.password != oldPassword) {
                return false;
            }
            account.password = newPassword;
            store_.saveAllData();
            return true;
        }
    }
    return false;
}