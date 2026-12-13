cmake_minimum_required(VERSION 3.12)  # 设置CMake最低版本要求
project(BETowersRising)                          # 项目名称（对应TARGET）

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
add_compile_options(/utf-8)


file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS
    "src/*.cpp"
    "src/*.h"
    "src/*.hpp"
)
add_executable(
    ${PROJECT_NAME} 
    ${PROJECT_SOURCES}
    app.cpp
)  
# 合并所有源文件
set(ALL_SOURCES ${PROJECT_SOURCES} app.cpp)
# ========== 创建源文件分组，保持目录结构 ==========
# 为每个源文件创建对应的VS过滤器（文件夹）
foreach(FILE ${ALL_SOURCES})
    # 确保文件路径是完整路径
    if(NOT IS_ABSOLUTE "${FILE}")
        set(FILE "${CMAKE_CURRENT_SOURCE_DIR}/${FILE}")
    endif()
    
    # 获取文件的相对路径
    file(RELATIVE_PATH REL_PATH "${CMAKE_CURRENT_SOURCE_DIR}" "${FILE}")
    # 获取文件所在目录
    get_filename_component(FILE_DIR "${REL_PATH}" DIRECTORY)
    
    # 特殊处理app.cpp，放在根目录
    if("${REL_PATH}" MATCHES "^app\.cpp$")
        set(FILE_DIR "")
    elseif("${FILE_DIR}" STREQUAL "")
        # 其他根目录文件
        set(FILE_DIR "root")
    endif()
    
    # 将文件添加到对应的源文件组
    if("${FILE_DIR}" STREQUAL "")
        # 根目录文件，直接放在项目根级别
        source_group("" FILES "${FILE}")
    else()
        source_group("${FILE_DIR}" FILES "${FILE}")
    endif()
endforeach()

# 引入 engine 目录
add_subdirectory(engine)
# 链接库
target_link_libraries(${PROJECT_NAME} PRIVATE Engine)
target_include_directories(${PROJECT_NAME} PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/engine
)


SET_TARGET_PROPERTIES(${PROJECT_NAME} PROPERTIES LINK_FLAGS "/PROFILE")
if(WIN32)
    message(STATUS "Configuring for Windows platform")
    # 设置VS调试工作目录为输出目录（确保相对路径资源查找正确）
    # 这行代码是设置 Visual Studio 调试器的工作目录。让我用简单的例子解释它的作用：设置后，你可以在 VS 中按 F5 调试程序时，工作目录默认是 .sln 文件所在的目录（通常是项目根目录）
    set_target_properties(${PROJECT_NAME} PROPERTIES
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:${PROJECT_NAME}>"
    )

else()
    message(FATAL_ERROR "Unsupported platform")
endif()
