#include "service_manager.h"

#include "input_utils.h"

#include <algorithm>
#include <iomanip>
#include <iostream>

using namespace std;

ServiceManager::ServiceManager(DataStore& store)
    : store_(store) {
}

void ServiceManager::addRepair(const string& residentId) {
    RepairRecord record; // 新报修记录
    record.repairId = nextRepairId();
    record.residentId = residentId;
    record.submitDate = readDate("报修日期（直接回车使用今天）：");
    record.description = readLine("请描述报修内容：");
    record.status = "待处理";
    record.reply = "已受理，等待物业处理。";

    store_.repairs.push_back(record);
    store_.saveAllData();
    cout << "报修提交成功，报修单号为 " << record.repairId << "，当前状态：待处理。\n";
}

void ServiceManager::addComplaint(const string& residentId) {
    ComplaintRecord record; // 新投诉记录
    record.complaintId = nextComplaintId();
    record.residentId = residentId;
    record.submitDate = readDate("投诉日期（直接回车使用今天）：");
    record.description = readLine("请描述投诉内容：");
    record.status = "待处理";
    record.reply = "物业已收到投诉，正在跟进。";

    store_.complaints.push_back(record);
    store_.saveAllData();
    cout << "投诉提交成功，投诉单号为 " << record.complaintId << "，当前状态：待处理。\n";
}

void ServiceManager::listRepairsForResident(const string& residentId) const {
    printSeparator();
    cout << "我的报修记录\n";
    printSeparator();
    cout << padCell("单号", 9) << padCell("日期", 14) << padCell("状态", 12)
         << padCell("报修内容", 28) << "处理说明\n";
    printSeparator();

    int count = 0; // 找到的记录数
    for (const RepairRecord& record : store_.repairs) {
        if (record.residentId == residentId) {
            cout << padCell(to_string(record.repairId), 9) << padCell(record.submitDate, 14)
                 << padCell(record.status, 12) << padCell(record.description, 28)
                 << record.reply << '\n';
            ++count;
        }
    }
    if (count == 0) {
        cout << "暂无报修记录。\n";
    }
}

void ServiceManager::listComplaintsForResident(const string& residentId) const {
    printSeparator();
    cout << "我的投诉记录\n";
    printSeparator();
    cout << padCell("单号", 9) << padCell("日期", 14) << padCell("状态", 12)
         << padCell("投诉内容", 28) << "物业回复\n";
    printSeparator();

    int count = 0; // 找到的记录数
    for (const ComplaintRecord& record : store_.complaints) {
        if (record.residentId == residentId) {
            cout << padCell(to_string(record.complaintId), 9) << padCell(record.submitDate, 14)
                 << padCell(record.status, 12) << padCell(record.description, 28)
                 << record.reply << '\n';
            ++count;
        }
    }
    if (count == 0) {
        cout << "暂无投诉记录。\n";
    }
}

void ServiceManager::listAllRepairs() const {
    printSeparator();
    cout << "住户报修报表\n";
    printSeparator();
    cout << padCell("单号", 9) << padCell("住户编号", 12) << padCell("姓名", 12)
         << padCell("日期", 14) << padCell("状态", 12) << "报修内容\n";
    printSeparator();
    for (const RepairRecord& record : store_.repairs) {
        cout << padCell(to_string(record.repairId), 9) << padCell(record.residentId, 12)
             << padCell(residentName(record.residentId), 12) << padCell(record.submitDate, 14)
             << padCell(record.status, 12) << record.description << '\n';
    }
    cout << "共计 " << store_.repairs.size() << " 条报修记录。\n";

    // 统计各状态数量，体现报表的“计算”功能。
    int pending = 0;   // 待处理数量
    int processing = 0; // 处理中数量
    int finished = 0; // 已完成数量
    for (const RepairRecord& record : store_.repairs) {
        if (record.status == "待处理") {
            ++pending;
        } else if (record.status == "处理中") {
            ++processing;
        } else if (record.status == "已完成") {
            ++finished;
        }
    }
    cout << "状态统计：待处理 " << pending << "，处理中 " << processing
         << "，已完成 " << finished << "。\n";
}

void ServiceManager::listAllComplaints() const {
    printSeparator();
    cout << "住户投诉报表\n";
    printSeparator();
    cout << padCell("单号", 9) << padCell("住户编号", 12) << padCell("姓名", 12)
         << padCell("日期", 14) << padCell("状态", 12) << "投诉内容\n";
    printSeparator();
    for (const ComplaintRecord& record : store_.complaints) {
        cout << padCell(to_string(record.complaintId), 9) << padCell(record.residentId, 12)
             << padCell(residentName(record.residentId), 12) << padCell(record.submitDate, 14)
             << padCell(record.status, 12) << record.description << '\n';
    }
    cout << "共计 " << store_.complaints.size() << " 条投诉记录。\n";

    int pending = 0;   // 待处理数量
    int processing = 0; // 处理中数量
    int finished = 0; // 已完成数量
    for (const ComplaintRecord& record : store_.complaints) {
        if (record.status == "待处理") {
            ++pending;
        } else if (record.status == "处理中") {
            ++processing;
        } else if (record.status == "已完成") {
            ++finished;
        }
    }
    cout << "状态统计：待处理 " << pending << "，处理中 " << processing
         << "，已完成 " << finished << "。\n";
}

void ServiceManager::processRepair() {
    listAllRepairs();
    const int repairId = readInt("请输入要处理的报修单号：", 1, 100000000); // 目标单号
    RepairRecord* target = nullptr; // 找到的报修记录
    for (RepairRecord& record : store_.repairs) {
        if (record.repairId == repairId) {
            target = &record;
            break;
        }
    }
    if (target == nullptr) {
        cout << "未找到该报修单。\n";
        return;
    }

    cout << "当前状态：" << target->status << "，当前说明：" << target->reply << '\n';
    target->status = chooseStatus();
    target->reply = readLine("处理说明：");
    store_.saveAllData();
    cout << "报修单处理结果已保存。\n";
}

void ServiceManager::processComplaint() {
    listAllComplaints();
    const int complaintId = readInt("请输入要处理的投诉单号：", 1, 100000000); // 目标单号
    ComplaintRecord* target = nullptr; // 找到的投诉记录
    for (ComplaintRecord& record : store_.complaints) {
        if (record.complaintId == complaintId) {
            target = &record;
            break;
        }
    }
    if (target == nullptr) {
        cout << "未找到该投诉单。\n";
        return;
    }

    cout << "当前状态：" << target->status << "，当前回复：" << target->reply << '\n';
    target->status = chooseStatus();
    target->reply = readLine("物业回复：");
    store_.saveAllData();
    cout << "投诉单处理结果已保存。\n";
}

string ServiceManager::residentName(const string& residentId) const {
    for (const Resident& resident : store_.residents) {
        if (resident.residentId == residentId) {
            return resident.name;
        }
    }
    return "未知住户";
}

int ServiceManager::nextRepairId() const {
    int maxId = 0; // 当前最大报修单号
    for (const RepairRecord& record : store_.repairs) {
        maxId = max(maxId, record.repairId);
    }
    return maxId + 1;
}

int ServiceManager::nextComplaintId() const {
    int maxId = 0; // 当前最大投诉单号
    for (const ComplaintRecord& record : store_.complaints) {
        maxId = max(maxId, record.complaintId);
    }
    return maxId + 1;
}

string ServiceManager::chooseStatus() const {
    cout << "\n请选择新状态：\n";
    cout << "1. 待处理\n";
    cout << "2. 处理中\n";
    cout << "3. 已完成\n";
    const int choice = readInt("选择：", 1, 3); // 状态菜单编号
    if (choice == 1) {
        return "待处理";
    }
    if (choice == 2) {
        return "处理中";
    }
    return "已完成";
}