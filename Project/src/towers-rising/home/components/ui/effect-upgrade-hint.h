#ifndef EFFECT_UPGRADE_HINT_H
#define EFFECT_UPGRADE_HINT_H

#include "core/component/component.h"
#include "core/component/component-register.h"

namespace Boo {
    class Node;
    class Node2D;
}

/**
 * @brief 建筑物升级箭头提示组件
 * 创建子节点显示Upgrade箭头图片，上下往返移动(0 -> +range -> -range -> ...)
 */
class EffectUpgradeHint : public Boo::Component {
public:
    EffectUpgradeHint(std::string name, Boo::Node* node, std::string uuid = "");
    ~EffectUpgradeHint() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

private:
    Boo::Node2D* _m_ndSprite;   // 图片子节点
    float _m_curY;              // 当前Y偏移
    float _m_dir;               // 移动方向(1向上,-1向下)
    float _m_speedUp;           // 上移速度(像素/秒)
    float _m_speedDown;         // 下移速度(像素/秒，比上移快)
    float _m_range;             // 移动范围(±像素)
};

REGISTER_COMPONENT(EffectUpgradeHint, "EffectUpgradeHint")

#endif // EFFECT_UPGRADE_HINT_H
