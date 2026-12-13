# Boo-Engine-Towers-Rising
《孤境守卫》

## 构建

| 平台 | macOS 开发机 | Windows 开发机 | 编译与运行 |
| --- | --- | --- | --- |
| macOS | `./macOS/build.sh` | | 脚本编译、同步资源并启动游戏 |
| Windows | | `.\Windows\build.bat` | 脚本生成解决方案并按 Debug 或 Release 同步资源，在 Visual Studio 中编译运行 |
| Android | `./Android/build.sh` | `.\Android\build.bat` | 脚本准备资源和源码链接，在 Android Studio 中编译运行 |
| HarmonyOS | `./HarmonyOS/build.sh` | `.\HarmonyOS\build.bat` | 脚本准备资源和源码链接，在 DevEco Studio 中编译运行 |

每个构建入口独立执行所在平台的流程。终端在每一步开始时打印 `[STEP]`，并逐条显示已复制的文件。

构建脚本先检查 `Project/icon.png` 和资源配置，再删除旧的项目资源目录并重新复制。下表的 `<项目名>` 来自 `Project/setting.json` 的 `Project.name`，当前为 `TowersRising`。该目录内放置 `setting.json` 和过滤后的 `assets/`。

| 平台 | 项目资源目录 | `Project/icon.png` 的覆盖目标 |
| --- | --- | --- |
| macOS | `macOS/build/<项目名>/` | `macOS/build/icon.png` |
| Windows | `Windows/build/<Debug 或 Release>/<项目名>/` | `Windows/build/<Debug 或 Release>/icon.png` |
| Android | `Android/app/src/main/assets/<项目名>/` | `Android/app/src/main/res/drawable/icon.png` |
| HarmonyOS | `HarmonyOS/entry/src/main/resources/rawfile/<项目名>/` | `HarmonyOS/entry/src/main/resources/base/media/icon.png`、`HarmonyOS/AppScope/resources/base/media/app_icon.png` |

## 本地签名

- Android：工程不引用私有发布密钥。Android Studio 调试构建使用开发者本机生成的调试密钥；发布包需要由发布者配置自己的签名。
- HarmonyOS：公共配置的 `signingConfigs` 为空，产品不绑定签名名称。请在 DevEco Studio 为自己的设备配置自动签名后运行真机；公共工程不携带开发者的证书路径和口令。
- 证书、密钥、`local.properties`、签名属性文件和 `HarmonyOS/build-profile.local.json5` 均应保留在本机，不提交。`build-profile.local.json5` 仅作备份，不会自动加载。

签名口令和证书曾进入旧提交，应更换曾暴露的口令及相应签名材料。历史清理后，已有克隆应重新克隆，避免旧提交被再次合入。
