#!/bin/bash
# Boo-Engine Linux Build Script

echo "=========================================="
echo "Boo-Engine Linux 编译运行脚本"
echo "=========================================="

# 第一步：创建虚拟目录（软链接）
echo "第一步：创建虚拟目录（软链接）"
echo "=========================================="

# 根目录路径（根据你的实际位置调整）
ROOT_DIR="../../Boo-Engine"  # 从引擎目录下

# 检查并创建engine软链接
if [ -L "engine" ]; then
    echo "✓ engine 软链接已存在"
elif [ -d "engine" ]; then
    echo "✗ engine 目录已存在（非软链接），请手动删除后重试"
    exit 1
else
    ln -s "$ROOT_DIR/engine" engine
    echo "✓ 创建 engine 软链接成功"
fi

# ai 软链接
if [ -L "ai" ]; then
    echo "✓ ai 软链接已存在"
elif [ -d "ai" ]; then
    echo "✗ ai 目录已存在（非软链接），请手动删除后重试"
    exit 1
else
    ln -s "$ROOT_DIR/ai" ai
    echo "✓ 创建 ai 软链接成功"
fi

echo ""
echo "✓ 第一步完成：虚拟目录创建成功"
echo ""

# 第二步：准备构建目录
echo "=========================================="
echo "第二步：配置和编译"
echo "=========================================="

# 检查build目录是否存在，不存在则创建
if [ ! -d "build" ]; then
    mkdir build
    echo "✓ 创建 build 目录"
fi

cd build

# 第三步：运行 CMake 配置
echo ""
echo "运行 CMake 配置..."
cmake .. -DCMAKE_BUILD_TYPE=Debug

# 检查 CMake 是否成功
if [ $? -ne 0 ]; then
    echo "✗ CMake 配置失败，请检查错误信息"
    exit 1
fi

# 第四步：编译
echo ""
echo "开始编译..."
# 使用 make，自动检测 CPU 核心数加速编译
make -j$(nproc)

# 检查编译是否成功
if [ $? -ne 0 ]; then
    echo "✗ 编译失败，请检查错误信息"
    exit 1
fi

echo ""
echo "✓ 编译完成！"

# 第五步：准备运行环境
echo "=========================================="
echo "第三步：准备运行环境"
echo "=========================================="

# 复制动态库到运行目录（如果需要）
# 如果 Vulkan 在系统路径，可以跳过
# 如果使用自定义 Vulkan 库：
# if [ -d "../engine/libs/vulkan/lib/linux/lib" ]; then
#     echo "复制 Vulkan 动态库..."
#     cp -r ../engine/libs/vulkan/lib/linux/lib/*.so* . 2>/dev/null || true
# fi

# 第六步：运行程序
echo ""
echo "=========================================="
echo "第四步：运行 BooEngine"
echo "=========================================="

# 设置 LD_LIBRARY_PATH 以便程序能找到动态库（如果需要）
# export LD_LIBRARY_PATH=.:$LD_LIBRARY_PATH

# 运行可执行文件
if [ -f "./BooEngine" ]; then
    echo "启动 BooEngine..."
    echo ""
    # # 彻底清除 Wayland 相关环境变量
    # unset WAYLAND_DISPLAY
    # unset XDG_SESSION_TYPE
    # # 强制 X11
    # export DISPLAY=:0
    # export GDK_BACKEND=x11
    # export QT_QPA_PLATFORM=xcb
    # # 打印调试信息
    # echo "=========================================="
    # echo "WAYLAND_DISPLAY=$WAYLAND_DISPLAY"
    # echo "XDG_SESSION_TYPE=$XDG_SESSION_TYPE"
    # echo "DISPLAY=$DISPLAY"
    # echo "=========================================="

    # echo $XDG_SESSION_TYPE
    # ps aux | grep Xorg
    # export GLFW_PLATFORM=x11
    ./BooEngine
else
    echo "✗ 找不到可执行文件 ./BooEngine"
    echo "请检查编译是否成功"
    exit 1
fi