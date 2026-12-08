#include "data_store.h"
#include "web_server.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace std;

namespace {
// 在常见的启动目录中寻找 web/index.html。
// 返回值：找到时返回项目根目录，否则返回空路径。
filesystem::path findProjectRoot(const char* executablePath) {
    vector<filesystem::path> candidates; // 可能包含 web 目录的路径
    candidates.push_back(filesystem::current_path());
    const filesystem::path executable = filesystem::absolute(executablePath); // 当前程序路径
    candidates.push_back(executable.parent_path());
    candidates.push_back(executable.parent_path().parent_path());
    candidates.push_back(executable.parent_path().parent_path().parent_path());

    for (const filesystem::path& candidate : candidates) {
        if (filesystem::exists(candidate / "web" / "index.html")) {
            return filesystem::weakly_canonical(candidate);
        }
    }
    return {};
}

// 测试或自动化运行时可通过环境变量禁用自动打开浏览器。
bool browserDisabled() {
#ifdef _WIN32
    char* value = nullptr; // 环境变量值
    size_t length = 0;     // 环境变量长度
    if (_dupenv_s(&value, &length, "PROPERTY_NO_BROWSER") == 0 && value != nullptr) {
        free(value);
        return true;
    }
    return false;
#else
    return getenv("PROPERTY_NO_BROWSER") != nullptr;
#endif
}
} // namespace

// 可视化版本入口。
// 先初始化 C++ 数据仓库，再启动本地 Web 服务并自动打开浏览器。
int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    try {
        const filesystem::path projectRoot = findProjectRoot(argv[0]); // 项目根目录
        if (projectRoot.empty()) {
            cerr << "未找到 web/index.html，请在项目根目录运行 property_gui.exe。\n";
            return 1;
        }
        filesystem::current_path(projectRoot);

        DataStore store("data"); // 数据仓库
        if (!store.initialize()) {
            cerr << "数据初始化失败。\n";
            return 1;
        }

        int port = 18080; // 默认服务端口
        if (argc >= 2) {
            try {
                port = stoi(argv[1]);
            } catch (const exception&) {
                cerr << "端口参数无效，将使用 18080。\n";
            }
        }
        const bool openBrowser = !browserDisabled();
        return runPropertyWebServer(store, "web", port, openBrowser);
    } catch (const exception& error) {
        cerr << "可视化程序发生异常：" << error.what() << '\n';
        return 1;
    }
}