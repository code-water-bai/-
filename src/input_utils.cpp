#include "input_utils.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>

using namespace std;

// 去掉字符串首尾空白字符，避免用户误输入空格造成编号无法匹配。
string trim(const string& text) {
    const string whitespace = " \t\r\n"; // 需要去除的空白字符集合
    const size_t first = text.find_first_not_of(whitespace); // 第一个非空白位置
    if (first == string::npos) {
        return "";
    }
    const size_t last = text.find_last_not_of(whitespace); // 最后一个非空白位置
    return text.substr(first, last - first + 1);
}

// 文件使用竖线分隔字段，因此把用户文本中的竖线和换行替换掉。
string sanitizeText(const string& text) {
    string result = text; // 保存清理后的文本
    for (char& ch : result) {
        if (ch == '|' || ch == '\n' || ch == '\r') {
            ch = ' ';
        }
    }
    return trim(result);
}
// 统一处理控制台输入异常
static string readConsoleLine() {
    string input;
    if (getline(cin, input)) {
        return input;
    }
    if (cin.eof() && !cin.bad()) {
        throw InputEnded{};
    }
    throw runtime_error("控制台输入读取失败。");
}

// 统一读取整行，避免 getline 和 cin >> 混用导致残留换行符。
string readLine(const string& prompt, bool allowEmpty) {
    while (true) {
        cout << prompt;
        string input = trim(readConsoleLine());
        if (input.empty() && !allowEmpty) {
            cout << "输入不能为空，请重新输入。\n";
            continue;
        }
        if (input.find('|') != string::npos) {
            cout << "输入中不能包含竖线字符 |，请重新输入。\n";
            continue;
        }
        return input;
    }
}

// 读取整数时先存成字符串，再检查是否能完全转换成数字。
int readInt(const string& prompt, int minValue, int maxValue) {
    while (true) {
        const string input = readLine(prompt); // 用户输入的整数文本
        try {
            size_t usedLength = 0; // 已转换的字符数量
            const int value = stoi(input, &usedLength); // 转换后的整数
            if (usedLength == input.size() && value >= minValue && value <= maxValue) {
                return value;
            }
        } catch (const exception&) {
            // 转换失败时统一进入下面的提示。
        }
        cout << "输入无效，请输入 " << minValue << " 到 " << maxValue << " 之间的整数。\n";
    }
}

// 读取浮点数时同样先转换成字符串，便于准确判断输入是否完整。
double readDouble(const string& prompt, double minValue, double maxValue) {
    while (true) {
        const string input = readLine(prompt); // 用户输入的浮点数文本
        try {
            size_t usedLength = 0; // 已转换的字符数量
            const double value = stod(input, &usedLength); // 转换后的浮点数
            if (usedLength == input.size() && value >= minValue && value <= maxValue) {
                return value;
            }
        } catch (const exception&) {
            // 转换失败时统一进入下面的提示。
        }
        cout << "输入无效，请输入 " << minValue << " 到 " << maxValue << " 之间的数字。\n";
    }
}

// 金额的最小值设为 0，避免出现负收费或负余额。
double readAmount(const string& prompt) {
    return readDouble(prompt, 0.0, 100000000.0);
}

// 日期允许直接回车使用当前日期，适合快速完成报修和投诉录入。
string readDate(const string& prompt) {
    const string input = readLine(prompt, true); // 用户输入的日期
    return input.empty() ? currentDate() : sanitizeText(input);
}

// 使用 C++ 标准库获取本地时间，并格式化为 YYYY-MM-DD。
string currentDate() {
    const auto now = chrono::system_clock::now(); // 当前系统时间
    const time_t timeValue = chrono::system_clock::to_time_t(now); // 转为 C 风格时间
    tm localTime{}; // 保存本地日期时间
#ifdef _WIN32
    localtime_s(&localTime, &timeValue);
#else
    localtime_r(&timeValue, &localTime);
#endif
    char buffer[16] = {0}; // 存放格式化后的日期
    strftime(buffer, sizeof(buffer), "%Y-%m-%d", &localTime);
    return string(buffer);
}

// fixed + setprecision(2) 表示固定两位小数，符合人民币金额的显示习惯。
string formatMoney(double amount) {
    ostringstream output; // 用于拼接格式化文本
    output << fixed << setprecision(2) << amount;
    return output.str();
}

size_t displayWidth(const string& text) {
    size_t width = 0; // 累计显示宽度
    size_t index = 0; // 当前字节位置
    while (index < text.size()) {
        const unsigned char byte = static_cast<unsigned char>(text[index]); // 当前 UTF-8 首字节
        if (byte < 0x80) {
            ++width;
            ++index;
        } else if ((byte & 0xE0) == 0xC0) {
            ++width;
            index += 2;
        } else if ((byte & 0xF0) == 0xE0) {
            width += 2;
            index += 3;
        } else {
            width += 2;
            index += 4;
        }
    }
    return width;
}

string padCell(const string& text, size_t width) {
    string result = text; // 补空格后的单元格
    const size_t currentWidth = displayWidth(text); // 文本当前显示宽度
    if (currentWidth < width) {
        result.append(width - currentWidth, ' ');
    }
    return result;
}

// 打印分隔线，使各页面层次更清楚。
void printSeparator(int length, char symbol) {
    cout << string(length, symbol) << '\n';
}

void waitForEnter() {
    cout << "\n按回车键返回...";
    readConsoleLine();
}