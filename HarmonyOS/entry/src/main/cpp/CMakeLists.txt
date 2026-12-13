cmake_minimum_required(VERSION 3.12)  # 设置CMake最低版本要求
project(BooEngine)                          # 项目名称（对应TARGET）

set(CMAKE_CXX_STANDARD 20)            # -std=c++20
set(ENGINE_ROOT engine)

# 引入 engine 目录
add_subdirectory(engine)
file(GLOB_RECURSE PROJECT_SOURCES
    "src/*.cpp"
    "src/*.h"
    "src/*.hpp"
)
# 创建共享库
add_library(booengine SHARED
        ${PROJECT_SOURCES}
        boo-engine-ohos.cpp
)
# 链接库
target_link_libraries(booengine PRIVATE Engine)
target_include_directories(booengine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)