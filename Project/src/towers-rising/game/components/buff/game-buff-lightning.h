#ifndef GAME_BUFF_LIGHTNING_H
#define GAME_BUFF_LIGHTNING_H
#include <string>
#include <vector>
#include "../base/buff-base.h"
#include "core/component/component-register.h"

class GameActor;
class GameMonster;

/**
 * @brief 雷电Buff(3002，一次性伤害，效果可能持续)
 * 常驻组件：由GameActor基类在创建实体时挂载(只添加一次，后续复用)，
 * 目标被攻击未死亡且攻击者携带雷电Buff时由_applyAttackBuffs调用trigger。
 * trigger立即结算：寻找目标附近kChainRange范围内最近的kChainCount只同类型实体(怪物)，
 * 对其造成本次伤害damage的kChainRatio比例伤害(不含目标本身，伤害不带攻击者避免连锁)，
 * 并从主目标向每个被额外攻击的怪物发出一条射线(UISprite单图拉伸)，
 * 射线节点挂在map的top节点下(世界坐标)，GameBuffLightning只负责管理：
 * 节点池复用(每次触发不够则补建、多余的隐藏)，buff节点销毁时主动销毁射线；
 * 一次性效果：触发时定位一次(不跟随)，保持0.5秒后隐藏。
 * 同时在目标身上播放雷电劈中序列帧动效(ef-buff-3002/0-6.png，
 * 一次性节点播放一轮后由UIFrameAnimation自动销毁)。
 */
class GameBuffLightning : public BuffBase {
public:
    GameBuffLightning(std::string name, Boo::Node* node, std::string uuid = "");
    ~GameBuffLightning() override;

    void Update(float deltaTime) override;
    void OnDestroy() override;

    /**
     * @brief 初始化(常驻挂载时由GameActor调用)
     * @param target 作用目标(宿主实体，范围中心)
     */
    void init(GameActor* target);

    /**
     * @brief 触发雷电：立即结算范围伤害并重置存活计时，显示射线
     * @param damage 本次攻击伤害值(范围伤害基数)
     */
    void trigger(int damage);

    /**
     * @brief 是否处于效果展示中(存活计时未清零)
     */
    bool isActive() const { return _m_lifeTimer > 0.0f; }

private:
    void _strike();     // 结算范围伤害并收集本轮被额外攻击的目标
    void _playStrikeAnim(); // 在目标身上播放雷电劈中序列帧动效(一次)
    void _showRays();   // 按本轮目标数量显示/补建/隐藏射线节点(复用规则)
    void _updateRays(); // 定位射线(触发时调用一次：主目标中心->各目标中心)
    void _hideAllRays(); // 隐藏全部射线(计时归零时调用)

    GameActor* _m_target;        // 作用目标(范围中心，宿主实体)
    int _m_damage;                // 最近一次伤害基数(展示用)
    float _m_triggerCooldown = 0.0f; // 同一目标两次雷电至少间隔0.1秒
    float _m_lifeTimer;           // 存活计时(秒，>0为效果展示中)

    std::vector<Boo::Node2D*> _m_rays;        // 射线节点池(挂map top节点下，由本组件管理)
    std::vector<GameMonster*> _m_rayTargets;  // 本轮射线连接的额外目标(与节点下标对应)
};

REGISTER_COMPONENT(GameBuffLightning, "GameBuffLightning")

#endif // GAME_BUFF_LIGHTNING_H
