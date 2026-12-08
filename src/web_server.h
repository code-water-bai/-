#pragma once

#include "data_store.h"

#include <string>

// ============================================================
// 可视化 Web 服务模块
// 作用：启动一个仅监听本机地址的小型 HTTP 服务。
// 前端页面通过接口读取和修改 DataStore，从而实现鼠标、键盘交互。
// ============================================================

// 启动可视化服务。
// 参数 store：已经完成初始化的数据仓库。
// 参数 webRoot：web/index.html、styles.css、app.js 所在目录。
// 参数 startPort：首选端口，若被占用会自动尝试后续端口。
// 返回值：服务正常退出返回 0，启动失败返回 1。
int runPropertyWebServer(DataStore& store, const std::string& webRoot, int startPort = 18080, bool openBrowser = true);