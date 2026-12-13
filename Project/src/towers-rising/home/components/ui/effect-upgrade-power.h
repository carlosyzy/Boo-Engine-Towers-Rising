#ifndef EFFECT_UPGRADE_POWER_H
#define EFFECT_UPGRADE_POWER_H

#include "core/component/component.h"
#include "core/component/component-register.h"

namespace Boo {
    class Node;
    class Node2D;
    class UIBMFontText;
    class BMFontAsset;
}

/**
 * @brief 战力变化特效组件(复用模式)
 * 节点由HomeUI预创建并绑定本组件，默认隐藏；
 * show(before, after)：背景由左向右展开、文字渐显 -> 数字滚动 -> 停留后隐藏。
 * 展示中再次show会中断当前效果，直接按新数值重新播放(旧效果被覆盖)。
 */
class EffectUpgradePower : public Boo::Component {
public:
    EffectUpgradePower(std::string name, Boo::Node* node, std::string uuid = "");
    ~EffectUpgradePower() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    // 显示并播放战力变化(变化前/变化后)；展示中调用会覆盖当前效果重新播放
    void show(int before, int after);

private:
    void _createNodes();
    // 进入指定阶段(重置阶段计时)
    void _enterPhase(int phase);
    // 实测文本渲染宽度(按ink.fnt字形xadvance缩放计算)
    float _measureTextWidth(const std::string& text, int fontSize);
    // 懒加载ink字库资产
    bool _loadBMFont();
    void _layoutValues(int value);
    float _bottomAlignedY(const std::string& text, int fontSize);

    // 展示阶段
    enum class EPhase {
        None,   // 未展示(节点隐藏)
        Scale,  // 背景左端展开，文字渐显
        Roll,   // 左侧数字滚动before->after
        Hold,   // 滚动完成停留
    };

    Boo::Node2D* _m_ndBar;         // 条背景
    Boo::Node2D* _m_ndValue;       // 左侧滚动数字
    Boo::Node2D* _m_ndDelta;       // 右侧变化值(+N/-N)
    Boo::UIBMFontText* _m_valueText; // 左侧数字文本组件
    Boo::UIBMFontText* _m_deltaText; // 右侧变化值文本组件
    Boo::BMFontAsset* _m_bmFont;   // ink字库资产(测量文本用，懒加载)

    int _m_before;                // 变化前战力
    int _m_after;                 // 变化后战力
    EPhase _m_phase;              // 当前展示阶段
    float _m_elapsed;             // 当前阶段已播放时间(秒)
    std::string _m_delta;         // 本次变化值文本
};

REGISTER_COMPONENT(EffectUpgradePower, "EffectUpgradePower")

#endif // EFFECT_UPGRADE_POWER_H
