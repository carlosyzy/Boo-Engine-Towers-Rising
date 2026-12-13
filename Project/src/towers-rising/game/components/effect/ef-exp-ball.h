#ifndef EF_EXP_BALL_H
#define EF_EXP_BALL_H
#include "core/component/component-register.h"
#include "../../../global/global-config.h"
#include <string>

namespace Boo {
    class Node;
    class Node2D;
    class UITrail;
}

/**
 * @brief 经验球组件(挂载在top节点下的经验球节点上)
 * 三阶段状态机：
 * - Eject：从怪物销毁位置向上弹出(随机水平速度偏左/偏右)，重力下落回出生高度
 * - Idle ：落地静止，等待统一收取
 * - Fly  ：飞向玩家当前位置(每帧追踪，玩家移动时自然追踪)，到达后销毁节点
 * 节点销毁时通过GameEntity::gameMap->removeExpBall从经验球列表移除。
 * 使用全局映射的新经验图标(高度33，宽度按原图比例)，弹出和飞行时带墨黑拖尾，落地后暂停。
 */
class EfExpBall : public Boo::Component {
public:
    EfExpBall(std::string name, Boo::Node* node, std::string uuid = "");
    ~EfExpBall() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 初始化：记录出生位置并随机弹出参数
     * (水平速度随机向左/向右，落点自然偏移出生点偏左或偏右一点)
     * @param x/y 出生位置(怪物销毁位置，世界坐标)
     */
    void init(float x, float y);
    void setReward(const RewardItem& reward); // 改为奖励图标和x数量，飞到玩家时入账

    /**
     * @brief 开始飞向玩家(波清/结算前由GameMap::flyAllExpBalls统一触发)
     * 每帧追踪玩家当前位置，飞行时长按距离自适应(0.3~1.0秒)，到达后销毁
     */
    void flyToPlayer();

    /** 是否处于飞行阶段 */
    bool isEjecting() const { return _m_state == State::Eject; }
    bool isFlying() const { return _m_state == State::Fly; }

private:
    void _destroy(); // 销毁节点(带防重复)

    enum class State {
        Eject, // 弹出下落中
        Idle,  // 落地静止
        Fly,   // 飞向玩家
    };

    State _m_state;         // 当前阶段
    Boo::Node2D* _m_node;   // 经验球节点(top子节点)
    Boo::UITrail* _m_trail; // 飞行拖尾(默认不播放，飞行阶段播放)

    float _m_posX;          // 当前位置X
    float _m_posY;          // 当前位置Y
    float _m_velX;          // 弹出阶段水平速度(正右负左)
    float _m_velY;          // 弹出阶段垂直速度(正上)
    float _m_startY;        // 出生高度(落回此高度停止弹出阶段)

    float _m_flyStartX;     // 飞行起点X
    float _m_flyStartY;     // 飞行起点Y
    float _m_flyTimer;      // 飞行已用时间(秒)
    float _m_flyDuration;   // 飞行总时长(按距离自适应)
    unsigned _m_rewardToken = 0;
    RewardItem _m_reward;
    bool _m_rewardCollected = false;
};

REGISTER_COMPONENT(EfExpBall, "EfExpBall")

#endif // EF_EXP_BALL_H
