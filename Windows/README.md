# Boo Engine 项目

## 构建运行

在 `Windows\` 下执行 `.\build.bat`，选择 Debug 或 Release，直接回车默认选 Debug。脚本生成 `build\BETowersRising.sln`，并把资源、图标和运行 DLL 复制到所选配置的输出目录。在 Visual Studio 中打开解决方案，选择相同的配置后编译运行。

也可以执行 `.\build.bat Debug` 或 `.\build.bat Release` 跳过配置选择。

### 自定义复制

默认会复制 `icon.png`、`assets/` 和 `setting.json`。额外的复制项可在 `build.bat` 顶部取消示例注释，或新增一行 `set "BOO_COPY_01=..\Project\extra\config.json|config\custom.json"`。每行用不同的编号。来源相对于 `Windows\`，目标相对于选择的 `build\Debug\` 或 `build\Release\`。

目录示例 `set "BOO_COPY_02=..\Project\extra\textures|textures\custom"` 会把目录内的内容合并到输出目录的 `textures\custom\`。脚本会创建缺少的目标目录。

## 打包便携版

在 `Windows\` 下执行 `.\package.bat`，脚本会自动准备 Release 资源、编译 Release，并把游戏、资源及运行所需的 DLL 放进 `dist\`。任何一步失败都会停止打包。可以重命名并压缩整个 `dist\`，玩家解压后双击 `BETowersRising.exe`，其余文件需保留在同一发布目录。

打包输入均来自 `build\Release\`。运行 `build.bat` 时，脚本会复制 FFmpeg、可用的 MSVC 运行库，以及 Vulkan loader `vulkan-1.dll`（依次查找引擎目录、`VULKAN_SDK/Bin` 和系统 `System32`）。如果均未找到 DLL，构建脚本会报错退出。打包机用 Visual Studio 的 `dumpbin` 校验依赖，缺少构建文件会报错。玩家仍需 Vulkan 兼容的显卡驱动。
