#include "menu_system.h"

#include "input_utils.h"

#include <iostream>

using namespace std;

MenuSystem::MenuSystem(DataStore& store)
    : store_(store),
      authManager_(store),
      residentManager_(store),
      serviceManager_(store),
      feeManager_(store),
      reportManager_(store) {
}

void MenuSystem::run() {
    while (true) {
        const int loginResult = loginProcess(); // 登录页返回结果
        if (loginResult < 0) {
            cout << "感谢使用，系统已退出。\n";
            break;
        }
        if (loginResult == 0) {
            waitForEnter();
            continue;
        }

        const Account* account = authManager_.currentAccount(); // 当前登录账号
        if (account == nullptr) {
            cout << "登录状态异常，请重新登录。\n";
            authManager_.logout();
            continue;
        }

        if (account->role == UserRole::Admin) {
            adminMenu();
        } else {
            residentMenu(account->residentId);
        }

        authManager_.logout();
        store_.saveAllData();
        cout << "\n已退出当前账号，数据已保存。\n";
        waitForEnter();
    }
}

int MenuSystem::loginProcess() {
    printSeparator(78, '=');
    cout << "                 小区物业管理系统\n";
    cout << "           Community Property Management System\n";
    printSeparator(78, '=');
    cout << "1. 登录系统\n";
    cout << "0. 退出程序\n";
    cout << "演示管理员：admin / admin123\n";
    cout << "演示住户  ：R001 / 123456（其余 R002-R120 默认密码相同）\n";
    printSeparator(78, '=');

    const int choice = readInt("请选择：", 0, 1); // 登录页菜单编号
    if (choice == 0) {
        return -1;
    }

    // 最多允许连续尝试 3 次，与常见账号登录系统的做法一致。
    for (int attempt = 1; attempt <= 3; ++attempt) {
        cout << "\n第 " << attempt << " 次登录\n";
        const string loginName = readLine("账号："); // 用户输入的账号
        const string password = readLine("密码：");   // 用户输入的密码
        if (authManager_.login(loginName, password)) {
            const Account* account = authManager_.currentAccount(); // 登录后的账号
            if (account != nullptr) {
                cout << "登录成功，欢迎 "
                     << (account->role == UserRole::Admin ? "超级管理员" : "住户")
                     << "！\n";
            }
            return 1;
        }
        cout << "账号或密码错误，请重新输入。\n";
    }
    cout << "连续 3 次登录失败，已返回登录页。\n";
    return 0;
}

void MenuSystem::adminMenu() {
    while (true) {
        printSeparator(78, '=');
        cout << "超级管理员菜单\n";
        printSeparator(78, '=');
        cout << "1. 小区资料管理\n";
        cout << "2. 房型资料管理\n";
        cout << "3. 住户资料管理\n";
        cout << "4. 停车车位管理\n";
        cout << "5. 报修管理\n";
        cout << "6. 投诉管理\n";
        cout << "7. 物业收费管理\n";
        cout << "8. 统计与报表\n";
        cout << "9. 立即保存全部数据\n";
        cout << "0. 退出当前账号\n";
        printSeparator(78, '=');

        const int choice = readInt("请选择：", 0, 9); // 管理员菜单编号
        if (choice == 0) {
            return;
        }
        switch (choice) {
        case 1:
            communityMenu();
            break;
        case 2:
            roomTypeMenu();
            break;
        case 3:
            residentDataMenu();
            break;
        case 4:
            parkingAdminMenu();
            break;
        case 5:
            repairAdminMenu();
            break;
        case 6:
            complaintAdminMenu();
            break;
        case 7:
            feeAdminMenu();
            break;
        case 8:
            reportMenu();
            break;
        case 9:
            store_.saveAllData();
            cout << "全部数据已保存到 data 目录。\n";
            waitForEnter();
            break;
        default:
            break;
        }
    }
}

void MenuSystem::residentMenu(const string& residentId) {
    while (true) {
        printSeparator(78, '=');
        cout << "普通住户菜单（当前住户：" << residentId << "）\n";
        printSeparator(78, '=');
        cout << "1. 查询个人资料\n";
        cout << "2. 修改个人基本资料\n";
        cout << "3. 报修服务\n";
        cout << "4. 投诉服务\n";
        cout << "5. 查询我的车位\n";
        cout << "6. 物业收费查询与缴费\n";
        cout << "7. 修改登录密码\n";
        cout << "0. 退出当前账号\n";
        printSeparator(78, '=');

        const int choice = readInt("请选择：", 0, 7); // 住户菜单编号
        if (choice == 0) {
            return;
        }
        switch (choice) {
        case 1: {
            const Resident* resident = residentManager_.findResidentById(residentId); // 当前住户
            if (resident == nullptr) {
                cout << "未找到个人资料。\n";
            } else {
                residentManager_.showResidentInfo(*resident);
            }
            waitForEnter();
            break;
        }
        case 2:
            residentManager_.editOwnProfile(residentId);
            waitForEnter();
            break;
        case 3:
            repairResidentMenu(residentId);
            break;
        case 4:
            complaintResidentMenu(residentId);
            break;
        case 5:
            residentManager_.showParkingForResident(residentId);
            waitForEnter();
            break;
        case 6:
            feeResidentMenu(residentId);
            break;
        case 7:
            changeOwnPassword();
            waitForEnter();
            break;
        default:
            break;
        }
    }
}

void MenuSystem::communityMenu() {
    while (true) {
        printSeparator();
        cout << "小区资料管理\n";
        cout << "1. 查询小区资料\n";
        cout << "2. 修改小区资料\n";
        cout << "0. 返回上级菜单\n";
        printSeparator();
        const int choice = readInt("请选择：", 0, 2); // 子菜单编号
        if (choice == 0) {
            return;
        }
        if (choice == 1) {
            residentManager_.showCommunityInfo();
        } else {
            residentManager_.editCommunityInfo();
        }
        waitForEnter();
    }
}

void MenuSystem::roomTypeMenu() {
    while (true) {
        printSeparator();
        cout << "房型资料管理\n";
        cout << "1. 查询全部房型\n";
        cout << "2. 增加房型\n";
        cout << "3. 修改房型\n";
        cout << "4. 删除房型\n";
        cout << "0. 返回上级菜单\n";
        printSeparator();
        const int choice = readInt("请选择：", 0, 4); // 子菜单编号
        if (choice == 0) {
            return;
        }
        switch (choice) {
        case 1:
            residentManager_.listRoomTypes();
            break;
        case 2:
            residentManager_.addRoomType();
            break;
        case 3:
            residentManager_.editRoomType();
            break;
        case 4:
            residentManager_.deleteRoomType();
            break;
        default:
            break;
        }
        waitForEnter();
    }
}

void MenuSystem::residentDataMenu() {
    while (true) {
        printSeparator();
        cout << "住户资料管理\n";
        cout << "1. 显示全部住户\n";
        cout << "2. 查找住户\n";
        cout << "3. 增加住户\n";
        cout << "4. 修改住户\n";
        cout << "5. 删除住户\n";
        cout << "0. 返回上级菜单\n";
        printSeparator();
        const int choice = readInt("请选择：", 0, 5); // 子菜单编号
        if (choice == 0) {
            return;
        }
        switch (choice) {
        case 1:
            residentManager_.listResidents();
            break;
        case 2:
            residentManager_.searchResidents();
            break;
        case 3:
            residentManager_.addResident();
            break;
        case 4:
            residentManager_.editResident();
            break;
        case 5:
            residentManager_.deleteResident();
            break;
        default:
            break;
        }
        waitForEnter();
    }
}

void MenuSystem::parkingAdminMenu() {
    while (true) {
        printSeparator();
        cout << "停车车位管理\n";
        cout << "1. 显示全部车位\n";
        cout << "2. 按住户查询车位\n";
        cout << "3. 增加车位\n";
        cout << "4. 修改车位\n";
        cout << "5. 删除车位\n";
        cout << "0. 返回上级菜单\n";
        printSeparator();
        const int choice = readInt("请选择：", 0, 5); // 子菜单编号
        if (choice == 0) {
            return;
        }
        switch (choice) {
        case 1:
            residentManager_.listParkingSpaces();
            break;
        case 2:
            residentManager_.searchParkingByResident();
            break;
        case 3:
            residentManager_.addParkingSpace();
            break;
        case 4:
            residentManager_.editParkingSpace();
            break;
        case 5:
            residentManager_.deleteParkingSpace();
            break;
        default:
            break;
        }
        waitForEnter();
    }
}

void MenuSystem::repairAdminMenu() {
    while (true) {
        printSeparator();
        cout << "报修管理\n";
        cout << "1. 显示全部报修报表\n";
        cout << "2. 处理报修单\n";
        cout << "0. 返回上级菜单\n";
        printSeparator();
        const int choice = readInt("请选择：", 0, 2); // 子菜单编号
        if (choice == 0) {
            return;
        }
        if (choice == 1) {
            serviceManager_.listAllRepairs();
        } else {
            serviceManager_.processRepair();
        }
        waitForEnter();
    }
}

void MenuSystem::complaintAdminMenu() {
    while (true) {
        printSeparator();
        cout << "投诉管理\n";
        cout << "1. 显示全部投诉报表\n";
        cout << "2. 处理投诉单\n";
        cout << "0. 返回上级菜单\n";
        printSeparator();
        const int choice = readInt("请选择：", 0, 2); // 子菜单编号
        if (choice == 0) {
            return;
        }
        if (choice == 1) {
            serviceManager_.listAllComplaints();
        } else {
            serviceManager_.processComplaint();
        }
        waitForEnter();
    }
}

void MenuSystem::feeAdminMenu() {
    while (true) {
        printSeparator();
        cout << "物业收费管理\n";
        cout << "1. 查询收费项目\n";
        cout << "2. 增加收费项目\n";
        cout << "3. 修改收费项目\n";
        cout << "4. 删除收费项目\n";
        cout << "5. 向住户下发收费\n";
        cout << "0. 返回上级菜单\n";
        printSeparator();
        const int choice = readInt("请选择：", 0, 5); // 子菜单编号
        if (choice == 0) {
            return;
        }
        switch (choice) {
        case 1:
            feeManager_.showFeeItems();
            break;
        case 2:
            feeManager_.addFeeItem();
            break;
        case 3:
            feeManager_.editFeeItem();
            break;
        case 4:
            feeManager_.deleteFeeItem();
            break;
        case 5:
            feeManager_.showFeeItems();
            feeManager_.chargeResident();
            break;
        default:
            break;
        }
        waitForEnter();
    }
}

void MenuSystem::reportMenu() {
    while (true) {
        printSeparator();
        cout << "统计与报表\n";
        cout << "1. 小区综合统计\n";
        cout << "2. 房型种类与入住统计\n";
        cout << "3. 查询住户欠费状况\n";
        cout << "4. 按欠费金额排序显示\n";
        cout << "0. 返回上级菜单\n";
        printSeparator();
        const int choice = readInt("请选择：", 0, 4); // 子菜单编号
        if (choice == 0) {
            return;
        }
        switch (choice) {
        case 1:
            reportManager_.showSummary();
            break;
        case 2:
            reportManager_.showRoomTypeStatistics();
            break;
        case 3:
            reportManager_.queryArrears();
            break;
        case 4:
            reportManager_.showArrearsRanking();
            break;
        default:
            break;
        }
        waitForEnter();
    }
}

void MenuSystem::repairResidentMenu(const string& residentId) {
    while (true) {
        printSeparator();
        cout << "住户报修服务\n";
        cout << "1. 提交报修\n";
        cout << "2. 查询我的报修记录\n";
        cout << "0. 返回上级菜单\n";
        printSeparator();
        const int choice = readInt("请选择：", 0, 2); // 子菜单编号
        if (choice == 0) {
            return;
        }
        if (choice == 1) {
            serviceManager_.addRepair(residentId);
        } else {
            serviceManager_.listRepairsForResident(residentId);
        }
        waitForEnter();
    }
}

void MenuSystem::complaintResidentMenu(const string& residentId) {
    while (true) {
        printSeparator();
        cout << "住户投诉服务\n";
        cout << "1. 提交投诉\n";
        cout << "2. 查询我的投诉记录\n";
        cout << "0. 返回上级菜单\n";
        printSeparator();
        const int choice = readInt("请选择：", 0, 2); // 子菜单编号
        if (choice == 0) {
            return;
        }
        if (choice == 1) {
            serviceManager_.addComplaint(residentId);
        } else {
            serviceManager_.listComplaintsForResident(residentId);
        }
        waitForEnter();
    }
}

void MenuSystem::feeResidentMenu(const string& residentId) {
    while (true) {
        printSeparator();
        cout << "物业收费查询与缴费\n";
        cout << "1. 查询收费项目\n";
        cout << "2. 查询我的预付款和欠费\n";
        cout << "3. 充值预付款\n";
        cout << "4. 缴纳欠费\n";
        cout << "5. 查看我的待缴账单\n";  // 新增
        cout << "6. 按账单号缴费\n";      // 新增
        cout << "0. 返回上级菜单\n";
        printSeparator();
        const int choice = readInt("请选择：", 0, 6); // 子菜单编号
        if (choice == 0) {
            return;
        }
        switch (choice) {
        case 1:
            feeManager_.showFeeItems();
            break;
        case 2:
            feeManager_.showResidentFeeStatus(residentId);
            break;
        case 3:
            feeManager_.rechargeResident(residentId);
            break;
        case 4:
            feeManager_.payArrears(residentId);
            break;
        case 5: //新增
            feeManager_.showResidentBills(residentId);
            break;
        case 6: //新增
            feeManager_.payBill(residentId);
            break;
        default:
            break;
        }
        waitForEnter();
    }
}

void MenuSystem::changeOwnPassword() {
    const Account* account = authManager_.currentAccount(); // 当前登录账号
    if (account == nullptr) {
        cout << "未登录，无法修改密码。\n";
        return;
    }

    cout << "当前账号：" << account->loginName << '\n';
    const string oldPassword = readLine("请输入旧密码："); // 旧密码
    const string newPassword = readLine("请输入新密码："); // 新密码
    const string confirmPassword = readLine("请再次输入新密码："); // 确认密码
    if (newPassword != confirmPassword) {
        cout << "两次输入的新密码不一致，修改失败。\n";
        return;
    }
    if (authManager_.changePassword(oldPassword, newPassword)) {
        cout << "密码修改成功，并已保存到文件。\n";
    } else {
        cout << "旧密码错误，修改失败。\n";
    }
}