- fastgltf 库鸿蒙不支持
- freetype2 库鸿蒙不支持
- shaderc 库
```
# 1. 克隆源码
git clone https://github.com/google/shaderc.git
cd shaderc
./utils/git-sync-deps

# 2. 使用鸿蒙 CMake 工具链编译
```
mkdir build
cd build
mkdir arm64-v8a
cd arm64-v8a
cmake -DCMAKE_TOOLCHAIN_FILE=/Users/yangzongyuan/software/OpenHarmony/Sdk/23/native/build/cmake/ohos.toolchain.cmake \
      -DOHOS_ARCH=arm64-v8a \
      -DCMAKE_BUILD_TYPE=Release \
      -DSHADERC_LIBRARY_TYPE=STATIC \
      -DSHADERC_SKIP_TESTS=ON \
      -DSHADERC_ENABLE_SHARED_CRT=OFF \
      ../..
make -j8
```
- 报错
```
[ 93%] Building CXX object libshaderc_util/CMakeFiles/shaderc_util.dir/src/args.cc.o
clang++: error: argument unused during compilation: '--gcc-toolchain=/Users/yangzongyuan/software/OpenHarmony/Sdk/23/native/llvm' [-Werror,-Wunused-command-line-argument]
make[2]: *** [libshaderc_util/CMakeFiles/shaderc_util.dir/src/args.cc.o] Error 1
make[1]: *** [libshaderc_util/CMakeFiles/shaderc_util.dir/all] Error 2
make: *** [all] Error 2
```
- 修改方案
shaderc根目录下修改CMakeLists.txt，添加以下内容：
```
project(shaderc)
# 添加下边的编译选项，解决警告问题
add_compile_options(-Wno-unused-command-line-argument)
```
- 编译 x86_64
```
mkdir build
cd build
mkdir x86_64
cd x86_64
cmake -DCMAKE_TOOLCHAIN_FILE=/Users/yangzongyuan/software/OpenHarmony/Sdk/23/native/build/cmake/ohos.toolchain.cmake \
      -DOHOS_ARCH=x86_64 \
      -DCMAKE_BUILD_TYPE=Release \
      -DSHADERC_LIBRARY_TYPE=STATIC \
      -DSHADERC_SKIP_TESTS=ON \
      -DSHADERC_ENABLE_SHARED_CRT=OFF \
      ../..
make -j8
```