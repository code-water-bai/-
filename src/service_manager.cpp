#include "service_manager.h"

#include "input_utils.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <ctime>

using namespace std;
namespace {
// 新增：获取当前时间，精确到秒，格式：YYYY-MM-DD HH:MM:SS
std::string getCurrentDateTime() {
    time_t now = time(nullptr);
    struct tm t;
    localtime_s(&t, &now); // VS环境安全版本，编译不报错
    char buf[24];
    sprintf_s(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
        t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
        t.tm_hour, t.tm_min, t.tm_sec);
    return std::string(buf);
}
} // namespace

ServiceManager::ServiceManager(DataStore& store)
    : store_(store) {
}

void ServiceManager::addRepair(const string& residentId) {
    RepairRecord record;
    record.repairId = nextRepairId();
    record.residentId = residentId;
    record.submitDate = readDate("报修日期（直接回车使用今天）：");
    record.description = readLine("请描述报修内容：");
    
    // ====== 修改：细化初始状态 + 自动记录受理时间 ======
    record.status = "已受理待派单";
    record.reply = "物业已受理，正在安排维修人员。";
    record.acceptTime = getCurrentDateTime(); // 自动写入精确到秒的受理时间

    store_.repairs.push_back(record);
    store_.saveAllData();
    cout << "报修提交成功，报修单号为 " << record.repairId << "，当前状态：已受理待派单。\n";
}


void ServiceManager::addComplaint(const string& residentId) {
    ComplaintRecord record; // 新投诉记录
    record.complaintId = nextComplaintId();
    record.residentId = residentId;
    record.submitDate = readDate("投诉日期（直接回车使用今天）：");
    record.description = readLine("请描述投诉内容：");
    
    // ====== 修改：细化初始状态 + 自动记录受理时间 ======
    record.status = "已受理待跟进";
    record.reply = "物业已受理投诉，正在安排专人核实跟进。";
    record.acceptTime = getCurrentDateTime(); // 自动写入精确到秒的受理时间

    store_.complaints.push_back(record);
    store_.saveAllData();
    cout << "投诉提交成功，投诉单号为 " << record.complaintId << "，当前状态：已受理待跟进。\n";
}


void ServiceManager::listRepairsForResident(const string& residentId) const {
    printSeparator();
    cout << "我的报修记录\n";
    printSeparator();
    
    int count = 0;
    for (const RepairRecord& record : store_.repairs) {
        if (record.residentId == residentId) {
            ++count;
            cout << "【报修单号】" << record.repairId << "  提交日期：" << record.submitDate << '\n';
            cout << "【报修内容】" << record.description << '\n';
            cout << "【当前状态】" << record.status << '\n';
            cout << "──────────────────────────────────────\n";
            
            // 倒序输出时间节点（最新的在最上面）
            if (!record.closeTime.empty()) {
                cout << "✓ " << record.closeTime << "  已结案\n";
            }
            if (!record.finishTime.empty()) {
                cout << (record.status == "维修完成待确认" ? "● " : "✓ ")
                     << record.finishTime << "  维修完成待确认\n";
            }
            if (!record.onSiteTime.empty()) {
                cout << (record.status == "现场维修处理中" ? "● " : "✓ ")
                     << record.onSiteTime << "  现场维修处理中\n";
            }
            if (!record.assignTime.empty()) {
                cout << (record.status == "已派单师傅上门中" ? "● " : "✓ ")
                     << record.assignTime << "  已派单师傅上门中\n";
            }
            if (!record.acceptTime.empty()) {
                cout << (record.status == "已受理待派单" ? "● " : "✓ ")
                     << record.acceptTime << "  已受理待派单\n";
            }
            
            cout << "【处理说明】" << record.reply << '\n';
            printSeparator();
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

    int count = 0; // 找到的记录数
    for (const ComplaintRecord& record : store_.complaints) {
        if (record.residentId != residentId) {
            continue;
        }
        ++count;
        cout << "【投诉单号】" << record.complaintId << "  提交日期：" << record.submitDate << '\n';
        cout << "【投诉内容】" << record.description << '\n';
        cout << "【当前状态】" << record.status << '\n';
        cout << "──────────────────────────────────────\n";

        // 倒序输出流程节点（最新的在最上面）。
        if (!record.closeTime.empty()) {
            cout << "✓ " << record.closeTime << "  已结案\n";
        }
        if (!record.resolveTime.empty()) {
            cout << (record.status == "处理完成待确认" ? "● " : "✓ ")
                 << record.resolveTime << "  处理完成待确认\n";
        }
        if (!record.verifyTime.empty()) {
            cout << (record.status == "核实中待反馈" ? "● " : "✓ ")
                 << record.verifyTime << "  核实中待反馈\n";
        }
        if (!record.assignTime.empty()) {
            cout << (record.status == "已分派专人核实" ? "● " : "✓ ")
                 << record.assignTime << "  已分派专人核实\n";
        }
        if (!record.acceptTime.empty()) {
            cout << (record.status == "已受理待跟进" ? "● " : "✓ ")
                 << record.acceptTime << "  已受理待跟进\n";
        }
        cout << "【物业回复】" << record.reply << '\n';
        printSeparator();
    }
    if (count == 0) {
        cout << "暂无投诉记录。\n";
    }
}

void ServiceManager::listAllRepairs() const {
    printSeparator();
    cout << "住户报修报表（全量）\n";
    printSeparator();

    int total = store_.repairs.size();
    if (total == 0) {
        cout << "暂无报修记录。\n";
        printSeparator();
        return;
    }

    // 逐单展示：基础信息 + 时间线流程
    for (const RepairRecord& record : store_.repairs) {
        cout << "【工单编号】" << record.repairId
             << "  【住户】" << residentName(record.residentId) << "（" << record.residentId << "）\n";
        cout << "【提交日期】" << record.submitDate
             << "  【当前状态】" << record.status << "\n";
        cout << "【报修内容】" << record.description << "\n";
        cout << "──────────────────────────────────────\n";

        // 倒序输出流程节点（最新状态在最上方）
        if (!record.closeTime.empty()) {
            cout << "✓ " << record.closeTime << "  已结案\n";
        }
        if (!record.finishTime.empty()) {
            cout << (record.status == "维修完成待确认" ? "● " : "✓ ")
                 << record.finishTime << "  维修完成待确认\n";
        }
        if (!record.onSiteTime.empty()) {
            cout << (record.status == "现场维修处理中" ? "● " : "✓ ")
                 << record.onSiteTime << "  现场维修处理中\n";
        }
        if (!record.assignTime.empty()) {
            cout << (record.status == "已派单师傅上门中" ? "● " : "✓ ")
                 << record.assignTime << "  已派单师傅上门中\n";
        }
        if (!record.acceptTime.empty()) {
            cout << (record.status == "已受理待派单" ? "● " : "✓ ")
                 << record.acceptTime << "  已受理待派单\n";
        }

        cout << "【处理说明】" << record.reply << "\n";
        printSeparator();
    }

    cout << "共计 " << total << " 条报修记录。\n";

    // 状态统计：同步更新为5个节点维度
    int s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0;
    for (const RepairRecord& record : store_.repairs) {
        if (record.status == "已受理待派单") s1++;
        else if (record.status == "已派单师傅上门中") s2++;
        else if (record.status == "现场维修处理中") s3++;
        else if (record.status == "维修完成待确认") s4++;
        else if (record.status == "已结案") s5++;
    }
    cout << "状态统计：已受理待派单 " << s1
         << "，已派单师傅上门中 " << s2
         << "，现场维修处理中 " << s3
         << "，维修完成待确认 " << s4
         << "，已结案 " << s5 << "。\n";
}


void ServiceManager::listAllComplaints() const {
    printSeparator();
    cout << "住户投诉报表（全量）\n";
    printSeparator();

    if (store_.complaints.empty()) {
        cout << "暂无投诉记录。\n";
        printSeparator();
        return;
    }

    // 逐单展示：基础信息 + 时间线流程。
    for (const ComplaintRecord& record : store_.complaints) {
        cout << "【投诉单号】" << record.complaintId
             << "  【住户】" << residentName(record.residentId) << "（" << record.residentId << "）\n";
        cout << "【提交日期】" << record.submitDate
             << "  【当前状态】" << record.status << "\n";
        cout << "【投诉内容】" << record.description << '\n';
        cout << "──────────────────────────────────────\n";

        if (!record.closeTime.empty()) {
            cout << "✓ " << record.closeTime << "  已结案\n";
        }
        if (!record.resolveTime.empty()) {
            cout << (record.status == "处理完成待确认" ? "● " : "✓ ")
                 << record.resolveTime << "  处理完成待确认\n";
        }
        if (!record.verifyTime.empty()) {
            cout << (record.status == "核实中待反馈" ? "● " : "✓ ")
                 << record.verifyTime << "  核实中待反馈\n";
        }
        if (!record.assignTime.empty()) {
            cout << (record.status == "已分派专人核实" ? "● " : "✓ ")
                 << record.assignTime << "  已分派专人核实\n";
        }
        if (!record.acceptTime.empty()) {
            cout << (record.status == "已受理待跟进" ? "● " : "✓ ")
                 << record.acceptTime << "  已受理待跟进\n";
        }
        cout << "【物业回复】" << record.reply << '\n';
        printSeparator();
    }

    cout << "共计 " << store_.complaints.size() << " 条投诉记录。\n";

    // 状态统计：同步更新为 5 个节点维度，兼容历史三级状态。
    int s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0;
    for (const ComplaintRecord& record : store_.complaints) {
        if (record.status == "已受理待跟进" || record.status == "待处理") s1++;
        else if (record.status == "已分派专人核实" || record.status == "处理中") s2++;
        else if (record.status == "核实中待反馈") s3++;
        else if (record.status == "处理完成待确认") s4++;
        else if (record.status == "已结案" || record.status == "已完成") s5++;
    }
    cout << "状态统计：已受理待跟进 " << s1
         << "，已分派专人核实 " << s2
         << "，核实中待反馈 " << s3
         << "，处理完成待确认 " << s4
         << "，已结案 " << s5 << "。\n";
}

void ServiceManager::processRepair() {
    listAllRepairs();
    const int repairId = readInt("请输入要处理的报修单号：", 1, 100000000);
    RepairRecord* target = nullptr;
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
    
    std::string newStatus = chooseStatus();
    target->status = newStatus;
    target->reply = readLine("处理说明：");

    // ====== 新增：根据新状态自动写入对应时间 ======
    if (newStatus == "已派单师傅上门中") {
        target->assignTime = getCurrentDateTime();
    } else if (newStatus == "现场维修处理中") {
        target->onSiteTime = getCurrentDateTime();
    } else if (newStatus == "维修完成待确认") {
        target->finishTime = getCurrentDateTime();
    } else if (newStatus == "已结案") {
        target->closeTime = getCurrentDateTime();
    }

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
    const string newStatus = chooseComplaintStatus();
    target->status = newStatus;
    target->reply = readLine("物业回复：");

    // 按推进到的状态写入对应节点时间，兼容历史三级状态。
    const string stamp = getCurrentDateTime();
    if (newStatus == "已受理待跟进" || newStatus == "待处理") {
        if (target->acceptTime.empty()) target->acceptTime = stamp;
    } else if (newStatus == "已分派专人核实" || newStatus == "处理中") {
        target->assignTime = stamp;
    } else if (newStatus == "核实中待反馈") {
        target->verifyTime = stamp;
    } else if (newStatus == "处理完成待确认") {
        target->resolveTime = stamp;
    } else if (newStatus == "已结案" || newStatus == "已完成") {
        target->closeTime = stamp;
    }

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
    cout << "\n请选择要推进到的状态：\n";
    cout << "1. 已受理待派单\n";
    cout << "2. 已派单师傅上门中\n";
    cout << "3. 现场维修处理中\n";
    cout << "4. 维修完成待确认\n";
    cout << "5. 已结案\n";
    const int choice = readInt("选择：", 1, 5);
    switch (choice) {
        case 1: return "已受理待派单";
        case 2: return "已派单师傅上门中";
        case 3: return "现场维修处理中";
        case 4: return "维修完成待确认";
        default: return "已结案";
    }
}

string ServiceManager::chooseComplaintStatus() const {
    cout << "\n请选择要推进到的状态：\n";
    cout << "1. 已受理待跟进\n";
    cout << "2. 已分派专人核实\n";
    cout << "3. 核实中待反馈\n";
    cout << "4. 处理完成待确认\n";
    cout << "5. 已结案\n";
    const int choice = readInt("选择：", 1, 5);
    switch (choice) {
        case 1: return "已受理待跟进";
        case 2: return "已分派专人核实";
        case 3: return "核实中待反馈";
        case 4: return "处理完成待确认";
        default: return "已结案";
    }
}
