#ifndef GAME_SCENE_H
#define GAME_SCENE_H

namespace Boo {
    class Scene;
}

class GameScene {
public:
    GameScene();
    ~GameScene();

    void create();
    void destroy();

private:
    Boo::Scene* m_scene;
};

#endif // GAME_SCENE_H