#ifndef HOME_SCENE_H
#define HOME_SCENE_H

namespace Boo {
    class Scene;
    class Node2D;
}

class HomeScene {
public:
    HomeScene();
    ~HomeScene();

    void create();
    void destroy();

private:
    Boo::Scene* m_scene;
};

#endif // HOME_SCENE_H
