#ifndef GAME_ACTOR_H
#define GAME_ACTOR_H
#include <string>
#include "core/component/component.h"
#include "game-object.h"
#include "game-object-type.h"

namespace Boo {
    class Node;
    class Node2D;
    class Component;
}

class GameUILifeBar;
class GameBuffBurn;
class GameBuffSlow;
class GameBuffLightning;

enum class HitCrit { Roll, Normal, Critical, Judgment };

/**
 * @brief 战斗单位基类(玩家/怪物/建筑物的公共基类，继承自GameObject)
 * 持有单位通用的id、类型、血量、受击与存活状态，以及根节点访问能力。
 * 派生类负责创建各自的显示节点与行为逻辑，并在血量归零时通过 _onDeath 处理死亡。
 */
class GameActor : public GameObject {
public:
    GameActor(std::string name, Boo::Node* node, std::string uuid = "");
    ~GameActor() override;

    void OnAwake() override;

    /**
     * @brief 获取实体id
     */
    int getId() const { return _m_id; }

    /**
     * @brief 获取实体类型
     */
    EObjectType getBaseType() const { return _m_baseType; }

    /**
     * @brief 获取最大血量
     */
    int getMaxHp() const { return _m_maxHp; }

    /**
     * @brief 获取当前血量
     */
    int getHp() const { return _m_hp; }

    /**
     * @brief 是否存活(未被击杀销毁)
     */
    virtual bool isAlive() const { return !_m_dead; }

    /**
     * @brief 获取根节点(用于获取位置)
     */
    Boo::Node2D* getNode2D() const { return _m_node; }

    /**
     * @brief 初始化属性：初始值=当前值(初始数据初始化后不再修改)
     * @param attack 攻击力
     * @param hp 血量
     * @param moveSpeed 移动速度
     */
    void initStats(int attack, int hp, int moveSpeed);

    /**
     * @brief 属性加成：当前 += 初始 * 加成比例
     * @param attackRatio 攻击力加成比例(0.5表示+50%初始攻击力)
     * @param hpRatio 血量加成比例
     * @param moveSpeedRatio 移动速度加成比例
     */
    void applyBonus(float attackRatio, float hpRatio, float moveSpeedRatio);

    /**
     * @brief 获取当前攻击力
     */
    int getAttack() const { return _m_attack; }

    /**
     * @brief 获取初始攻击力
     */
    int getInitAttack() const { return _m_initAttack; }

    /**
     * @brief 获取当前移动速度(像素/秒)
     */
    int getMoveSpeed() const { return _m_moveSpeed; }

    /**
     * @brief 获取初始移动速度(像素/秒)
     */
    int getInitMoveSpeed() const { return _m_initMoveSpeed; }

    /**
     * @brief 获取初始最大血量
     */
    int getInitMaxHp() const { return _m_initMaxHp; }

    /**
     * @brief 获取/设置装备的Buff id(Buff表，每个实体每局只能绑定一个，0=未绑定)
     * Buff结算统一在beAttack中处理(暴击/索取在攻击者侧，灼烧/迟钝/雷电挂载目标，净化在受击者侧)
     */
    int getBuffId() const { return _m_buffId; }
    void setBuffId(int buffId) { _m_buffId = buffId; }

    /**
     * @brief 调整当前移动速度(迟钝等Buff用，增减都在基础数值上折算后调整当前值)
     * @param delta 增量(负=减速)
     */
    void adjustMoveSpeed(int delta) { _m_moveSpeed += delta; }

    /**
     * @brief 定身(雷电等效果)：计数>0时实体不可移动(不影响移速数值)
     * freeze/unfreeze需配对调用；多个效果同时定身时计数叠加
     */
    void freeze() { _m_frozenCount++; }
    void unfreeze() { if (_m_frozenCount > 0) _m_frozenCount--; }
    bool isFrozen() const { return _m_frozenCount > 0; }

    /**
     * @brief 恢复生命(索取等Buff用)：加血飘字(+N)并刷新生命条
     * @param hp 恢复值
     */
    void recoverHp(int hp);

    /**
     * @brief 遭受攻击
     * @param damage 伤害值
     * @param attacker 攻击者(可选，用于暴击、索取及其他命中附效结算)
     * @param applyAttackerBuffs 是否结算攻击者Buff(默认true；
     *        附属攻击如分裂小箭传false，仅主攻击触发Buff)
     */
    virtual float getDodgeChance() const { return 0; }
    virtual float getCritChance() const { return 0; }
    virtual void beAttack(int damage, GameActor* attacker = nullptr, bool applyAttackerBuffs = true, HitCrit crit = HitCrit::Roll, int extraBuffId = 0);

    /**
     * @brief 绑定生命条组件(创建实体时由GameMap创建并传入init)
     * @param lifeBar 生命条组件
     */
    void setLifeBar(GameUILifeBar* lifeBar) { _m_lifeBar = lifeBar; }

    /**
     * @brief 获取生命条组件
     */
    GameUILifeBar* getLifeBar() const { return _m_lifeBar; }

    /**
     * @brief 销毁生命条节点并解除引用(怪物死亡时调用，生命条挂在top节点不随实体销毁)
     */
    void destroyLifeBar();

protected:
    /**
     * @brief 死亡回调：血量归零时触发，由派生类处理(如销毁节点、播放死亡动画)
     */
    virtual void _onDeath() {}

    Boo::Node2D* _m_node;            // 根节点(非渲染)
    int _m_id;                       // 实体id
    EObjectType _m_baseType;           // 实体类型
    int _m_initMaxHp;                // 初始最大血量(初始化后不再修改)
    int _m_maxHp;                    // 当前最大血量
    int _m_hp;                       // 当前血量
    int _m_initAttack;               // 初始攻击力(初始化后不再修改)
    int _m_attack;                   // 当前攻击力
    int _m_initMoveSpeed;            // 初始移动速度(初始化后不再修改)
    int _m_moveSpeed;                // 当前移动速度
    bool _m_dead;                    // 是否已死亡
    int _m_frozenCount;              // 定身计数(>0不可移动，雷电等效果用)
    std::string _m_displayName;      // 显示名(用于日志)
    GameUILifeBar* _m_lifeBar;      // 生命条组件(top节点下，受击时更新显示)

private:
    /**
     * @brief 目标未死亡时应用攻击者的持续性Buff(灼烧/迟钝/雷电常驻组件触发)
     */
    void _applyAttackBuffs(int buffId, int damage);

    /**
     * @brief 在生命条上方显示生命变化；怪物受伤显示深黑色伤害数字，暴击附带“暴击”
     */
    void _spawnLifeChangeHint(int value, bool add, bool crit = false, bool dodge = false);

    // 惰性获取Buff组件：用到时才创建并初始化一次(避免未用到也占用内存)，后续复用
    GameBuffBurn* _getBurn();
    GameBuffSlow* _getSlow();
    GameBuffLightning* _getLightning();

    int _m_buffId;                   // 装备的Buff id(Buff表，0=未绑定)
    GameBuffBurn* _m_burn;           // 常驻灼烧Buff组件(惰性创建，被攻击者触发)
    GameBuffSlow* _m_slow;           // 常驻迟钝Buff组件(惰性创建，被攻击者触发)
    GameBuffLightning* _m_lightning; // 常驻雷电Buff组件(惰性创建，被攻击者触发)
};

#endif // GAME_BASE_H
