#pragma once

// 启动资源手工维护在代码数组中；不扫描目录、不读取外部清单。
// 启动预载配置、字体、音频、home和icons图集、地图底图及头像边框。
// 动物和主页角色展示的图集在显示时异步加载；本局玩家、怪物及全部特效图集
// 在GameLoad中加载。家园升级特效还可在主页首次播放时按需异步加载。
// 未打入图集的建筑、弹窗大图和武器等仍按原流程加载散图。
inline constexpr const char* kHomeResourcePaths[] = {
    "configs/game-config.json",
    "configs/level-data.json",
    "configs/home-layout.json",
    "fonts/ink.fnt",
    "audios/bg-home.mp3",
    "audios/button.mp3",
    "images/border/border-atlas.atlas",
    "images/home/home-atlas.png",
    "images/home/home-atlas.atlas",
    "images/home/effect-upgrade-power-bg.png",
    "images/icons/icons-atlas.atlas",
    "images/icons/icons-atlas.png",
    "images/home/bg.png",
    "shader/ui.frag.spv",
    "shader/ui.vert.spv",
    "shader/ui.frag",
    "shader/ui.vert",
};

struct CurrentBuildingResource { const char* key; const char* image; };
inline constexpr CurrentBuildingResource kCurrentBuildingResources[] = {
    {"Home", "Main"},
    {"Home", "WallB"},
    {"Home", "WallF"},
    {"Willow", "Willow"},
    {"AppleTree", "AppleTree"},
    {"Walnut", "Walnut"},
    {"Farm", "Farm"},
    {"Bamboo", "Bamboo"},
    {"Kitchen", "Kitchen"},
    {"WarriorCamp", "WarriorCamp"},
    {"ArcherCamp", "ArcherCamp"},
};
