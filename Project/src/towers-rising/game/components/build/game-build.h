#ifndef GAME_BUILD_H
#define GAME_BUILD_H
#include "core/component/component-register.h"
#include <string>
#include "../base/game-actor.h"

namespace Boo {
    class Node;
    class Node2D;
    class UISprite;
}

class GameUILifeBar;

/**
 * @brief 建筑物组件(home主屋，可被怪物攻击)
 * 绑定在建筑节点上(无UISprite，纯控制节点)，负责：
 * - init(level)：初始化建筑等级与血量
 * - 子节点Sprite显示与主页home等级对应的主屋图片(images/element/Main{level}.png)
 * - 位置由GameMap按关卡布局设置；Main0～Main11尺寸按等级参考表设置，包含透明边距
 * - beAttack受击，血量归零时建筑不消失(仅隐藏血条，后续在此加特效)
 */
class GameBuild : public GameActor {
public:
    GameBuild(std::string name, Boo::Node* node, std::string uuid = "");
    ~GameBuild() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 建筑永远视为存活：血量归零后建筑不消失，
     *        怪物仍可锁定攻击(无伤害结算)，isAlive不因血量归零变false
     */
    bool isAlive() const override { return true; }

    /**
     * @brief 受击：血量已归零后不再结算(不扣血/不飘字/不刷新血条)
     */
    void beAttack(int damage, GameActor* attacker = nullptr, bool applyAttackerBuffs = true, HitCrit crit = HitCrit::Roll, int extraBuffId = 0) override;

    /**
     * @brief 初始化建筑：设置等级与血量，子节点显示对应等级的主屋图片
     * @param level 建筑等级(取GameData::getElementLevel("Home")，图片为images/element/Main{level}.png)
     * @param lifeBar 生命条组件(top节点下，建筑绿色，首次受击显示)
     * 最大生命等于入场时GlobalData::getPlayerHp()，不计装备或局内生命加成。
     */
    void init(int level, GameUILifeBar* lifeBar = nullptr);

    /**
     * @brief 获取建筑等级
     */
    int getLevel() const { return _m_level; }

private:
    /**
     * @brief 血量归零：建筑不消失(节点保留显示，后续加特效)，仅隐藏血条
     */
    void _onDeath() override;

    Boo::Node2D* _m_bodyNode;   // 显示子节点(Sprite)
    Boo::UISprite* _m_sprite;   // 建筑精灵
    int _m_level;               // 建筑等级
    float _m_deathDelay;        // 血量归零后延迟触发对局结束的计时(秒)
    bool _m_endTriggered;       // 是否已触发对局结束(防重复)
};

REGISTER_COMPONENT(GameBuild, "GameBuild")

#endif // GAME_BUILD_H
