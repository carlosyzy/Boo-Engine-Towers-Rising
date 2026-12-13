#include "load-scene.h"
#include "load-2d.h"
#include "boo.h"
#include "core/scene/scene.h"
#include "core/scene/node-2d.h"




void LoadScene::create()
{
    m_scene = new Boo::Scene("LoadScene");
    Boo::game->openScene(m_scene);
    m_scene->getRoot2D()->addComponent("Load2D");
   
}

void LoadScene::destroy() {}
