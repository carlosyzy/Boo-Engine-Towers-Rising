#include <iostream>
#include "boo.h"
#include "log.h"
#include "engine.h"
#include "core/platforms/macos/macos.h"
#include "src/launch.h"

int main()
{
    // 初始化引擎
    Engine *engine = new Engine("TowersRising");
    // 初始化启动器
    Launch *launch = new Launch();
    // 初始化macOS平台
    MacOSConfig macosConfig{};
    macosConfig.title = "TowersRising";
    macosConfig.icon = "icon.png";
    macosConfig.width = 315;
    macosConfig.height = 700;
    MacOS *macos = new MacOS(macosConfig);
    // 绑定平台
    engine->init(macos);
    macos->loop();
    // WindowConfig windowConfig{};
    // Boo::WindowConfig windowConfig{};
    // windowConfig.width = 315;
    // windowConfig.height = 700;
    // windowConfig.title = "Towers-Rising";
    // windowConfig.isFullscreen = false;
    // windowConfig.icon = "icon.png";
    //

    // engine->loop();
    return 0;
}

// Boo::InitConfig config{};
// config.name = "Towers-Rising";
// config.designWidth = 720;
// config.designHeight = 1280;
// config.fitMode = Boo::UIDesignFitMode::Width;
// config.alphaTime=0.3;
// Engine *engine = new Engine();
// engine->init(macos, config);

//
// launch->init();
// while (engine->isRunning())
// {
//     engine->tick();
// }