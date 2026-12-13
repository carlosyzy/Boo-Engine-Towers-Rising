#ifndef GAME_BUFF_BURN_H
#define GAME_BUFF_BURN_H
#include <string>
#include "../base/buff-base.h"
#include "core/component/component-register.h"

class GameActor;
class UIFrameAnimation;   // 帧动画组件(core/components/ui-frame-animation.h)

/**
 * @brief 灼烧Buff(3000，持续性，作用到目标)
 * 常驻组件：由GameActor基类在创建实体时挂载(只添加一次，后续复用)，
 * 目标被攻击未死亡且攻击者携带灼烧Buff时由_applyAttackBuffs调用trigger。
 * 每隔kBurnInterval秒对目标造成其基础生命值(getInitMaxHp)的kBurnRatio比例伤害，
 * 共作用kBurnCount次。trigger时只重置剩余次数：
 * - 未在灼烧中：间隔计时从0开始(第一次伤害在间隔kBurnInterval秒后，非立即)
 * - 灼烧中再次触发：不重置间隔计时(连续攻击不清CD)，仅重置剩余次数
 * 伤害不带攻击者(避免Buff连锁触发)。
 */
class GameBuffBurn : public BuffBase {
public:
    GameBuffBurn(std::string name, Boo::Node* node, std::string uuid = "");
    ~GameBuffBurn() override;

    void Update(float deltaTime) override;
    void OnDestroy() override;

    /**
     * @brief 初始化(常驻挂载时由GameActor调用)
     * @param target 作用目标(宿主实体)
     */
    void init(GameActor* target);

    /**
     * @brief 触发灼烧：重置剩余次数；灼烧中不重置间隔计时，未灼烧时间隔从0开始
     */
    void trigger();

    /**
     * @brief 是否正在灼烧中(剩余次数>0)
     */
    bool isBurning() const { return _m_remainHits > 0; }

private:
    GameActor* _m_target;        // 作用目标(宿主实体)
    float _m_timer;               // 伤害间隔计时(秒)
    int _m_remainHits;            // 剩余作用次数(0=未在灼烧)

    // 灼烧效果：专属子节点上循环播放序列帧动画，灼烧结束销毁
    Boo::Node2D* _m_effectNode;   // 怪物的特效子节点
    UIFrameAnimation* _m_effectAnim; // 效果帧动画组件

    void _playEffect();           // 创建/复用效果子节点并循环播放
    void _stopEffect();           // 停止播放并销毁效果子节点
};

REGISTER_COMPONENT(GameBuffBurn, "GameBuffBurn")

#endif // GAME_BUFF_BURN_H
