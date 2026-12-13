# Boo Engine 项目

## 构建运行

在 `macOS/` 下执行 `./build.sh`。脚本使用 CMake 编译，编译成功后同步资源和图标到 `build/`，然后启动游戏。

### 自定义复制

默认会复制 `icon.png`、`assets/` 和 `setting.json`。额外的复制项可在 `build.sh` 顶部的 `copy_items` 中取消示例注释，或添加一行 `'来源|目标'`。例如 `'../Project/extra/config.json|config/custom.json'` 会把文件复制到 `macOS/build/config/custom.json`。来源相对于 `macOS/`，目标相对于 `macOS/build/`。

目录示例 `'../Project/extra/textures|textures/custom'` 会把目录内的内容合并到 `build/textures/custom/`。脚本会创建缺少的目标目录。

## 打包便携版

先运行 `./build.sh`，再执行 `./package.sh`。打包脚本从 `build/` 读取可执行文件、`icon.png`、`lib/`、`vulkan/` 和项目名称对应的资源目录，生成 `dist/BETowersRising.app`。缺少文件时会输出缺失路径并退出。可以重命名并压缩整个 `dist/`，玩家解压后双击 `.app`。

默认使用临时签名（ad hoc），适用于本机验证。对外分发时可通过 `MACOS_SIGN_IDENTITY` 指定 Developer ID Application 签名身份，再完成 Apple 公证后发布。
