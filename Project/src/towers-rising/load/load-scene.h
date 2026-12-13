#pragma once

namespace Boo { class Scene; }

class LoadScene {
public:
    void create();
    void destroy();
private:
    Boo::Scene* m_scene = nullptr;
};
