cmake_minimum_required(VERSION 3.15)
project(BETowersRising)  # 修改为你的项目名称

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")
elseif(MSVC)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W4 /permissive-")
endif()

# 引入 engine 目录
add_subdirectory(engine)
# 收集项目源文件
file(GLOB_RECURSE PROJECT_SOURCES 
    "src/*.cpp"
    "src/*.h"
    "src/*.hpp"
)
# 创建可执行文件
add_executable(
    ${PROJECT_NAME} 
    ${PROJECT_SOURCES}
    app.cpp
) 
# 链接库
target_link_libraries(${PROJECT_NAME} PRIVATE Engine)
target_include_directories(${PROJECT_NAME} PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(APPLE)
    # macOS 平台
else()
    message(FATAL_ERROR "Unsupported platform")
endif()
