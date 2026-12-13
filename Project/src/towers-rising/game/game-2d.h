#ifndef GAME_2D_H
#define GAME_2D_H
#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>

namespace Boo {
    class Node;
    class Node2D;
    class AudioMusic;
}

class Game2D : public Boo::Component {
public:
    Game2D(std::string name, Boo::Node* node, std::string uuid = "");
    ~Game2D() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;
    void initBgAudio(); // 资源加载完成后才开始播放局内背景音乐
private:
    Boo::Node2D* m_node;
    int _bgAssetLoadId;
    Boo::AudioMusic *_bgAudio;
private:
    void createCamera2D();
    void createMapNode();
    void createUINode();
    void createLoadNode();
    void removeBgAudio();

   
};

REGISTER_COMPONENT(Game2D, "Game2D")

#endif // GAME_2D_H
