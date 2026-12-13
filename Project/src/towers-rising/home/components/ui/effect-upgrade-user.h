#pragma once
#include "core/component/component.h"
#include "core/component/component-register.h"
#include <functional>

namespace Boo { class Node2D; class UIBMFontText; }

// 720x1600全屏升级提示：面板整体上移并回弹，出现后立即显示关闭提示并允许点击关闭。
// 奖励仅展示，数据由HomeUI在加入升级队列前入账；关闭后通知HomeUI展示下一级。
class EffectUpgradeUser : public Boo::Component {
public:
    EffectUpgradeUser(std::string name, Boo::Node* node, std::string uuid = "");
    ~EffectUpgradeUser() override = default;
    void OnAwake() override;
    void OnEnable() override {}
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override {}
    void OnDisable() override {}
    void OnDestroy() override;
    // 等级参数为界面显示等级（Lv.1起），奖励为本次升级的实际数值。
    void init(int fromLevel, int toLevel, int goldReward, int powerReward,
        std::function<void()> onClose);
private:
    void _createMask();
    void _createPanel();
    void _updateShowAnimation();
    void _close();

    Boo::Node2D* _panel = nullptr;
    Boo::Node2D* _tips = nullptr;
    Boo::Node2D* _goldItem = nullptr;
    Boo::Node2D* _powerItem = nullptr;
    Boo::UIBMFontText* _fromLevel = nullptr;
    Boo::UIBMFontText* _toLevel = nullptr;
    Boo::UIBMFontText* _goldText = nullptr;
    Boo::UIBMFontText* _powerText = nullptr;
    float _elapsed = 0;
    bool _initialized = false;
    bool _closed = false;
    std::function<void()> _onClose;
};

REGISTER_COMPONENT(EffectUpgradeUser, "EffectUpgradeUser")
