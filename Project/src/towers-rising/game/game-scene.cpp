#include "game-scene.h"
#include "game-2d.h"
#include "boo.h"
#include "log.h"
#include "core/scene/scene.h"
#include "core/scene/node-2d.h"

GameScene::GameScene() : m_scene(nullptr) {}

GameScene::~GameScene() {}

void GameScene::create()
{
    LOGI("[TowersRising:GameScene]::create");

    m_scene = new Boo::Scene("GameScene");
    Boo::game->openScene(m_scene);

    Boo::Node2D* root2D = m_scene->getRoot2D();
    root2D->addComponent("Game2D");
}

void GameScene::destroy()
{
    LOGI("[TowersRising:GameScene]::destroy");
}
