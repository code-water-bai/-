cmake_minimum_required(VERSION 3.16)

project(PropertyManagementSystem LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 控制台版本与可视化版本共用的业务模块。
set(PROPERTY_COMMON_SOURCES
    src/input_utils.cpp
    src/data_store.cpp
    src/auth_manager.cpp
    src/resident_manager.cpp
    src/service_manager.cpp
    src/fee_manager.cpp
    src/report_manager.cpp
)

# 控制台菜单版本。
add_executable(property_system
    ${PROPERTY_COMMON_SOURCES}
    src/menu_system.cpp
    src/main.cpp
)

# 可视化 Web 界面版本：C++ 本地服务 + HTML/CSS/JavaScript 前端。
add_executable(property_gui
    ${PROPERTY_COMMON_SOURCES}
    src/web_server.cpp
    src/web_main.cpp
)

set_target_properties(property_system property_gui PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

if(WIN32)
    target_link_libraries(property_gui PRIVATE ws2_32 shell32)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(property_gui PRIVATE Threads::Threads)
endif()

if(MSVC)
    target_compile_options(property_system PRIVATE /utf-8 /W4)
    target_compile_options(property_gui PRIVATE /utf-8 /W4)
else()
    target_compile_options(property_system PRIVATE -Wall -Wextra -finput-charset=UTF-8 -fexec-charset=UTF-8)
    target_compile_options(property_gui PRIVATE -Wall -Wextra -finput-charset=UTF-8 -fexec-charset=UTF-8)
endif()