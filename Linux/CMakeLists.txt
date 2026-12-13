cmake_minimum_required(VERSION 3.12)  # 设置CMake最低版本要求
project(BooEngine)                          # 项目名称（对应TARGET）

set(CMAKE_CXX_STANDARD 20)            # -std=c++20
set(CMAKE_CXX_STANDARD_REQUIRED ON)    # 强制使用指定的C++标准
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # 生成compile_commands.json
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # GCC或Clang编译器
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")
elseif(MSVC)
    # MSVC编译器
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
if(UNIX AND NOT APPLE)
    set(BOO_ENGINE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/engine)
    add_custom_target(CopyResources ALL
        # 复制 assets 到 assets
        COMMAND ${CMAKE_COMMAND} -E rm -rf "${CMAKE_CURRENT_BINARY_DIR}/assets"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets" "${CMAKE_CURRENT_BINARY_DIR}/assets"
        COMMENT "复制 assets 到 assets"
        # 复制 vulkan 动态库
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOO_ENGINE_DIR}/libs/linux/vulkan "${CMAKE_CURRENT_BINARY_DIR}/lib"
        COMMENT "复制 vulkan 动态库到 lib"
    )
    add_dependencies(${PROJECT_NAME} CopyResources)
else()
    message(FATAL_ERROR "Unsupported platform")
endif()
