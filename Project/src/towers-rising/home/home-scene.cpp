#include "home-scene.h"
#include "home-2d.h"
#include "home-3d.h"
#include "boo.h"
#include "log.h"
#include "core/scene/scene.h"
#include "core/scene/node-2d.h"
#include "core/scene/node-3d.h"

HomeScene::HomeScene() : m_scene(nullptr) {}

HomeScene::~HomeScene() {}

void HomeScene::create()
{
    LOGI("[TowersRising:HomeScene]::create");

    // 配置与本地数据(玩家/建筑/签到/任务/角色)已在load场景统一初始化，
    // 普通返回主页不重复加载；设置清缓存后重新进入LoadScene初始化。

    // 1. 创建场景
    m_scene = new Boo::Scene("HomeScene");
    Boo::game->openScene(m_scene);

    // 2. 初始化 2D 和 3D 组件
    Boo::Node2D* root2D = m_scene->getRoot2D();
    root2D->addComponent("Home2D");
  
    Boo::Node3D* root3D = m_scene->getRoot3D();
    root3D->addComponent("Home3D");
}

void HomeScene::destroy()
{
    LOGI("[TowersRising:HomeScene]::destroy");
}
