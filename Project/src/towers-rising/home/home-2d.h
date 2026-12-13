#ifndef HOME_2D_H
#define HOME_2D_H

#include "core/component/component.h"
#include "core/component/component-register.h"

namespace Boo {
    class Node;
    class Node2D;
    class AudioMusic;
}

class Home2D : public Boo::Component {
public:
    Home2D(std::string name, Boo::Node* node, std::string uuid = "");
    ~Home2D() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

private:
    int _bgAssetLoadId;
    int _preloadAssetLoadId;
    int _m_debugItemSeq;    // 调试列表item序号(工厂创建时递增)
    Boo::AudioMusic *_bgAudio;
private:
    void createCamera2D();
    void createMapNode();
    void createUINode();
    void createDebugListView(); // 主页调试列表：绑定UIListView组件并设置属性与回调
    void initBgAudio();
    void removeBgAudio();
    void preloadGameResources();
};

REGISTER_COMPONENT(Home2D, "Home2D")

#endif // HOME_2D_H
