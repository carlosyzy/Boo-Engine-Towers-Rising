#include <iostream>
#include "boo.h"
#include "engine.h"
#include "core/platforms/windows/windows.h"
#include "src/launch.h"


int main()
{
    // 初始化引擎
    Engine *engine = new Engine("TowersRising");
    // 初始化启动器
    Launch *launch = new Launch();
    // 初始化Windows平台
    WindowsConfig windowsConfig{};
    windowsConfig.title = "孤境守卫";
    windowsConfig.icon = "icon.png";
    windowsConfig.width = 450;
    windowsConfig.height = 850;
    Windows *windows = new Windows(windowsConfig);
    // 绑定平台
    engine->init(windows);
    windows->loop();
    return 0;
}
