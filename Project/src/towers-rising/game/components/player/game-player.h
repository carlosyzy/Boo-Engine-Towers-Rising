#ifndef GAME_PLAYER_H
#define GAME_PLAYER_H
#include "core/component/component-register.h"
#include <string>
#include <vector>
#include "../base/game-actor.h"
#include "../../../global/global-config.h"

namespace Boo {
    class Node;
    class Node2D;
    class UISprite;
    class AtlasAsset;
}

class UIFrameAnimation;
class GameMonster;
class GameUILifeBar;
struct SkillConfig;   // 武器内嵌技能配置(global-config.h)


/**
 * @brief Game场景玩家组件(继承自GameActor，总控类，非渲染节点)
 * 挂在位于地图上的玩家根节点上，本身无UISprite，负责控制两个子节点：
 *  - 玩家节点(Sprite)：绑定UISprite与帧动画组件，播放站立/行走动画
 *  - 武器节点(Weapon)：绑定UISprite，显示弓等武器贴图
 * 同时控制玩家移动、左右翻转与地图反向移动(玩家始终处于屏幕中心)。
 * 移动状态由外部(GameMap)通过 setMoveState 传入，
 * Update 只负责刷新玩家移动与居中。
 */
class GamePlayer : public GameActor {
public:
    GamePlayer(std::string name, Boo::Node* node, std::string uuid = "");
    ~GamePlayer() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 设置玩家是否受控(由GameLoad/GameMgr编排：资源加载/过场期间禁用，
     *        禁用时跳过移动与地图居中，避免覆盖过场动画)
     */
    void setControlEnabled(bool enabled);

    /**
     * @brief 设置移动状态(由GameMap传入摇杆方向；松开时方向为(0,0))
     * @param dx 方向X(-1~1，右为正；松开为0)
     * @param dy 方向Y(-1~1，上为正；松开为0)
     */
    void setMoveState(float dx, float dy);

    /**
     * @brief 初始化角色：设置玩家默认使用的角色id，按角色重新加载站立/行走帧
     * @param roleId 角色id
     * @param lifeBar 生命条组件(top节点下，玩家绿色，首次受击显示)
     */
    void initRole(int roleId, GameUILifeBar* lifeBar = nullptr);

    /**
     * @brief 初始化武器：设置装备的武器id，并配置攻击范围/CD/箭资源
     * @param weaponId 武器id
     */
    void initWeapon(int weaponId);

    /**
     * @brief 施加局内Buff被动加成(选择Buff后由GameMgr调用，比例基于基础值立即作用)：
     *        保存本局修正，再统一重算最终属性；射速按基础CD线性缩短
     * @param attackRatio 攻击力加成比例(如0.1表示+10%基础攻击力)
     * @param hpRatio 生命加成比例
     * @param moveSpeedRatio 移速加成比例
     * @param attackSpeedRatio 攻速加成比例(缩短基础攻击CD的比例)
     */
    void applyInGameBonus(double attackRatio, double hpRatio, double moveSpeedRatio, double attackSpeedRatio);

    /**
     * @brief 激活选择的Buff(选择确认后由GameMgr调用)：
     *        绑定Buff ID，并重置风波计数。
     * @param buffId 选择的Buff id(Buff表)
     */
    void activateBuff(int buffId);

    // Three independent, run-local skill switches. Enabling one preserves the others.
    const CombatStats& getBattleStats() const { return _m_stats; }
    float getDodgeChance() const override {return _m_stats.dodge;}
    float getCritChance() const override {return _m_stats.crit;}
    bool enableSkill(int skillId);
    bool hasSkill(int skillId) const;
    bool applyAddition(int optionId);
    bool isDoubleEnabled() const { return _m_doubleEnabled; }
    bool isPierceEnabled() const { return _m_pierceEnabled; }
    int getWeaponId() const { return _m_weaponId; }
    int getAttackWeaponBuff() const { return _m_attackWeaponBuff; }
    bool isSplitEnabled() const { return _m_splitEnabled; }

    /**
     * @brief 获取当前锁定的攻击目标(最近怪物，带攻击范围/CD逻辑)
     */
    GameMonster* getAttackTarget() const { return _m_attackTarget; }

    /**
     * @brief 获取武器攻击范围
     */
    float getBaseAttackRange() const { return _m_baseAttackRange; }
    float getAttackRange() const { return _m_attackRange; }

    /**
     * @brief 获取玩家当前世界坐标X(以地图中心为原点)
     */
    float getPosX() const { return _m_posX; }

    /**
     * @brief 获取玩家当前世界坐标Y(以地图中心为原点)
     */
    float getPosY() const { return _m_posY; }

    /**
     * @brief 获取武器(弓)节点
     */
    Boo::Node2D* getWeaponNode() const { return _m_weaponNode; }

private:
    int _m_attackWeaponBuff = 0;
    int _m_windShots = 0;
    bool _m_doubleEnabled = false;
    bool _m_pierceEnabled = false;
    bool _m_splitEnabled = false;
    StatBonus _m_runBonus;
    CombatStats _m_stats;
    void _refreshStats();
    void _playRecoveryAnimation();
    void _buildFrameList(const std::string& base, int count, std::vector<std::string>& out);
    void _playAnimation(float interval, const std::vector<std::string>& frames);
    void _createChildren();
    void _createRangeNode();                   // 创建攻击范围显示节点(默认隐藏)
    void _updateRangeVisible();                // 攻击范围1.5倍内有怪物时显示范围图
    void _updateAttackTarget(float deltaTime); // 每帧检测最近怪物，更新朝向/武器，并处理攻击范围与CD
    void _updateWeaponTransform(float aimX, float aimY); // 刷新武器位置与角度(瞄准方向，无目标时用玩家朝向)
    void _spawnSkill(GameMonster* target);     // 通过GameMap统一创建技能
    void _spawnSplitArrows(GameMonster* mainTarget, float startX, float startY); // 分散技能：发射±20度的两支直线箭
    void _spawnDoubleArrow(GameMonster* mainTarget, float startX, float startY); // 双发技能：并排额外发射一支箭

    /**
     * @brief 死亡回调：进入死亡状态(角色/弓半透明、血条与攻击范围隐藏、
     *        不可攻击也不可被攻击，仍可操作移动)，倒计时kReviveDelay后由Update复活
     */
    void _onDeath() override;

    void _revive();                            // 复活：恢复显示与满血，可重新攻击/被攻击

    Boo::Node2D* _m_playerNode;        // 玩家节点(Sprite + 帧动画)
    Boo::Node2D* _m_weaponNode;        // 武器节点(Weapon，弓)
    Boo::UISprite* _m_weaponSprite;    // 武器显示组件
    UIFrameAnimation* _m_frameAnim;    // 帧动画组件(挂在玩家节点)
    Boo::AtlasAsset* _m_animationAtlas = nullptr;
    bool _m_usesAtlas = false;

    Boo::Node2D* _m_rangeNode;         // 攻击范围显示节点(玩家子节点，默认隐藏)
    bool _m_rangeVisible;              // 攻击范围当前显示状态(避免每帧重复setActive)

    std::vector<std::string> _m_idleFrames;  // 站立帧
    std::vector<std::string> _m_walkFrames;  // 行走帧
    float _m_idleInterval;           // 站立帧间隔(秒，来自配置)
    float _m_walkInterval;           // 行走帧间隔(秒，来自配置)

    float _m_dirX;                   // 移动方向X(状态传入)
    float _m_dirY;                   // 移动方向Y(状态传入)
    bool _m_moving;                  // 是否正在移动
    bool _m_controlEnabled;          // 是否受控(默认禁用，GameMgr选择确认后启用)
    bool _m_animWalk;                // 当前播放的动画是否为行走(避免重复重播)

    float _m_faceX;                  // 玩家朝向X(归一化，移动时更新，无目标时武器/翻转使用)
    float _m_faceY;                  // 玩家朝向Y(归一化)

    float _m_posX;                 // 玩家位置X(世界坐标)
    float _m_posY;                 // 玩家位置Y(世界坐标)

    float _m_maxX;                 // 移动边界X
    float _m_maxY;                 // 移动边界Y

    int _m_roleId;                 // 当前角色id
    int _m_weaponId;               // 当前武器id
    const SkillConfig* _m_skillConfig;  // 当前武器内嵌技能配置
    float _m_baseAttackRange = 0;
    float _m_attackRange;          // 攻击范围
    float _m_attackCd;             // 攻击CD(秒)
    float _m_attackCdTimer;        // 攻击CD倒计时(秒)
    GameMonster* _m_attackTarget;  // 当前攻击目标(用于CD重置判断)
    float _m_deadTimer;            // 死亡后已等待时间(秒，到kReviveDelay复活)
};

REGISTER_COMPONENT(GamePlayer, "GamePlayer")

#endif // GAME_PLAYER_H
