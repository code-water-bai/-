#pragma once

#include <string>
// 标准输入结束时通知主程序退出
struct InputEnded {};

// ============================================================
// 输入与显示工具模块
// 作用：统一处理命令输入、数字校验、日期和金额格式。
// 好处：菜单代码不必重复写校验逻辑，程序也更不容易因错误输入崩溃。
// ============================================================

// 去掉字符串首尾空格。
// 参数 text：原始字符串。
// 返回值：去掉首尾空格后的字符串。
std::string trim(const std::string& text);

// 将文本净化为适合单行文件保存的形式。
// 参数 text：用户输入的文本。
// 返回值：把换行和竖线替换为空格后的文本（竖线是本系统文件字段分隔符）。
std::string sanitizeText(const std::string& text);

// 读取一行文本。
// 参数 prompt：显示给用户的提示。
// 参数 allowEmpty：是否允许直接按回车得到空字符串。
// 返回值：去掉首尾空格后的输入内容。
std::string readLine(const std::string& prompt, bool allowEmpty = false);

// 读取一个整数，并检查是否位于闭区间 [minValue, maxValue]。
// 参数 prompt：输入提示。
// 参数 minValue：允许的最小值。
// 参数 maxValue：允许的最大值。
// 返回值：校验通过的整数。
int readInt(const std::string& prompt, int minValue, int maxValue);

// 读取一个浮点数，并检查是否位于闭区间 [minValue, maxValue]。
// 参数 prompt：输入提示。
// 参数 minValue：允许的最小值。
// 参数 maxValue：允许的最大值。
// 返回值：校验通过的浮点数。
double readDouble(const std::string& prompt, double minValue, double maxValue);

// 读取金额，金额不能为负数。
// 参数 prompt：输入提示。
// 返回值：非负金额。
double readAmount(const std::string& prompt);

// 读取日期；用户直接回车时使用系统当前日期。
// 参数 prompt：输入提示。
// 返回值：用户输入的日期或当前日期。
std::string readDate(const std::string& prompt);

// 获取当前日期，格式为 YYYY-MM-DD。
// 返回值：当前本地日期字符串。
std::string currentDate();

// 将金额格式化为保留两位小数的字符串。
// 参数 amount：金额。
// 返回值：格式化后的金额文本。
std::string formatMoney(double amount);

// 计算文本在控制台中大约占用的显示宽度。
// 一个汉字通常占两个英文字符宽度，因此不能直接用 string::size() 对齐中文表格。
// 参数 text：待计算文本。
// 返回值：显示宽度。
std::size_t displayWidth(const std::string& text);

// 在文本右侧补空格，使其达到指定显示宽度。
// 参数 text：表格单元格文本。
// 参数 width：目标显示宽度。
// 返回值：补齐后的文本。
std::string padCell(const std::string& text, std::size_t width);

// 打印一条分隔线，用于改善菜单显示效果。
// 参数 length：分隔线长度。
// 参数 symbol：组成分隔线的字符。
void printSeparator(int length = 78, char symbol = '-');

// 等待用户按回车，便于阅读完当前页面后继续。
void waitForEnter();