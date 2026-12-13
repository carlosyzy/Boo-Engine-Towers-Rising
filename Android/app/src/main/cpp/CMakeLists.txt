cmake_minimum_required(VERSION 3.12)  # 设置CMake最低版本要求
project(BooEngineTest)                          # 项目名称（对应TARGET）

set(CMAKE_CXX_STANDARD 20)            # -std=c++20
set(ENGINE_ROOT engine)

# 引入 engine 目录
add_subdirectory(engine)

file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS
    "src/*.cpp"
    "src/*.h"
    "src/*.hpp"
)

add_library(BooEngine SHARED
        ${PROJECT_SOURCES}
        boo-engine-android.cpp  # Android JNI 入口
)
# 链接库
target_link_libraries(BooEngine PRIVATE Engine)
target_include_directories(BooEngine PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)





