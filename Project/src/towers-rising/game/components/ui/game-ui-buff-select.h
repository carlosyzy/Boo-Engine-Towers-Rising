#pragma once
#include "core/component/component.h"
#include "core/component/component-register.h"
#include <functional>
#include <vector>

namespace Boo { class Node2D; class UISprite; class UIBMFontText; }

// Opening-only random Buff reel; wave skill selection remains a separate UI.
class UIGameBuffSelect : public Boo::Component {
public:
    UIGameBuffSelect(std::string name, Boo::Node* node, std::string uuid = "");
    void OnAwake() override;
    void OnEnable() override {}
    void Update(float deltaTime) override;
    void LateUpdate(float) override {}
    void OnDisable() override {}
    void OnDestroy() override;
    bool start(const std::vector<int>& ids, int selectedId, std::function<void(int)> onConfirm);
private:
    static float _rollDuration();
    static constexpr float kItemSpacing = 130.0f;
    static float _scrollProgress(float time);
    static float _itemX(int index, float distance, int count);
    void _refreshReel();
    Boo::Node2D* _viewport = nullptr;
    Boo::Node2D* _bonusRoot = nullptr;
    Boo::Node2D* _confirmButton = nullptr;
    Boo::UIBMFontText* _buffName = nullptr;
    Boo::Node2D* _nameOrnaments = nullptr;
    Boo::UIBMFontText* _description = nullptr;
    std::vector<Boo::Node2D*> _items;
    std::vector<Boo::UISprite*> _itemSprites;
    std::vector<int> _ids;
    std::function<void(int)> _onConfirm;
    int _targetIndex = 0;
    float _elapsed = 0;
    bool _started = false;
    bool _settled = false;
    bool _confirmed = false;
    bool _consumed = false;
};

REGISTER_COMPONENT(UIGameBuffSelect, "UIGameBuffSelect")
