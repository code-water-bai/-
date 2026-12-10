#include "data_store.h"
#include "menu_system.h"

#include <exception>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#endif

#include "input_utils.h"
using namespace std;

// 程序入口。
// 执行顺序：设置控制台编码 -> 初始化数据文件和演示数据 -> 进入菜单系统。
int main() {
#ifdef _WIN32
    // Windows 控制台默认不一定是 UTF-8。源代码和数据文件使用 UTF-8，
    // 因此这里主动切换到 UTF-8，保证中文菜单和报表正常显示。
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    try {
        DataStore store("data"); // 数据仓库，数据保存在程序工作目录的 data 文件夹
        if (!store.initialize()) {
            cerr << "数据初始化失败，程序结束。\n";
            return 1;
        }

        MenuSystem menu(store); // 菜单系统对象
        menu.run();
        return 0;
    }
    catch (const InputEnded&) {
        cout << "\n输入已结束，系统已退出。\n";
        return 0;
    }
    catch (const exception& error) {
        cerr << "程序发生异常：" << error.what() << '\n';
        return 1;
    }
}