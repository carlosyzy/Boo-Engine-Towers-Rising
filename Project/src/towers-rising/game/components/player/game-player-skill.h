#ifndef GAME_PLAYER_SKILL_H
#define GAME_PLAYER_SKILL_H
#include <string>
#include <vector>
#include <set>
#include <cmath>
#include "core/component/component.h"
#include "core/component/component-register.h"

namespace Boo {
    class Node;
    class Node2D;
    class UISprite;
}

class UIFrameAnimation;
class GameActor;
enum class HitCrit;
class GameMonster;
struct SkillConfig;   // 武器内嵌技能配置(global-config.h)

// 技能箭类型：主攻击(玩家普攻箭，命中触发攻击者属性) / 附属攻击(分裂小箭等衍生箭，命中不触发属性)
enum class EPlayerAttackSource : int {
    Main = 0,  // 主攻击
    Sub = 1,   // 附属攻击(分裂等衍生)
};

/**
 * @brief 玩家技能组件：技能箭(直接继承Boo::Component)
 * 挂在箭父节点(非渲染)上，OnAwake创建显示子节点；
 * init按技能配置(is_frame区分单图/序列帧)设置速度/贴图/尺寸，
 * 箭头(图片最右侧)位于父节点中心点。
 * 所有箭沿发射时锁定的方向直线飞行，每箭独立结算伤害与Buff。
 * 普通箭命中即销毁，或飞行距离达到发射时攻击范围的1.5倍时销毁。
 * 穿透箭对经过的每只怪物只命中一次，抵达game-map固定坐标±1000边界时销毁。
 * 伤害取攻击者当前攻击力。
 */
class GamePlayerSkill : public Boo::Component {
public:
    GamePlayerSkill(std::string name, Boo::Node* node, std::string uuid = "");
    ~GamePlayerSkill() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 初始化技能箭
     * @param config 武器内嵌技能配置(速度/贴图/尺寸)
     * @param attacker 攻击者
     * @param target 目标怪物
     * @param damageOverride 伤害覆盖值(>=0时生效，如分裂小箭；-1=取攻击者当前攻击力)
     * @param sizeScale 尺寸缩放(1=原尺寸)
     * @param type 技能箭类型(主攻击命中触发属性，附属攻击如分裂小箭不触发)
     */
    void init(const SkillConfig* config, GameActor* attacker, GameMonster* target,
              int damageOverride = -1, float sizeScale = 1.0f,
              EPlayerAttackSource type = EPlayerAttackSource::Main);

    /**
     * @brief 启用穿透模式(穿透技能主箭，由GameMap在init后调用)
     * 箭沿发射方向直线飞行(不追踪目标)，对经过的怪物逐个结算伤害(每只一次)，
     * 命中不销毁，地图坐标任一轴达到±maxDist时销毁，与发射点无关
     * @param maxDist 地图半宽/半高边界（当前1000）
     */
    void setPierce(float maxDist);
    void setMaxFlyDistance(float distance) { _m_maxFlyDist = distance; }
    void armWindWave() { _m_windWaveArmed = true; }

    /**
     * @brief 启用直线飞行模式(主攻击箭/双发副箭)
     * 攻击瞬间锁定朝向，之后不再追踪目标；飞行路线上碰到怪物即结算并销毁
     * (与穿透不同：穿透命中不销毁)
     * @param straight 是否启用
     * @param dirX/dirY 指定飞行方向(可选，如双发副箭与主箭平行同向；
     *                  传0,0=自动按发射点->目标当前位置方向锁定)
     */
    void tryJudgment();
    void setStraight(bool straight, float dirX = 0.0f, float dirY = 0.0f);

private:
    float _remainingStraightDistance(float x, float y, float dirX, float dirY, float flown) const;
    int _m_extraBuffId = 0;
    HitCrit _m_launchCrit{};
    float _m_postHitDistance = 0.0f;
    void _destroy();        // 销毁箭节点(带防重复)
    bool _targetAlive();    // 目标是否仍存活(在怪物数组中)
    void _updateStraight(float deltaTime); // 直线飞行帧更新(单目标命中销毁/穿透多目标)

    Boo::Node2D* _m_node;           // 技能节点(父节点，非渲染)
    GameActor* _m_attacker;        // 攻击者(释放技能的实体)
    GameMonster* _m_target;         // 目标
    bool _m_windWaveArmed = false;
    bool _m_inited;                 // 是否已完成初始化

    Boo::Node2D* _m_childNode;      // 显示子节点(箭图片)
    UIFrameAnimation* _m_childFrameAnim; // 显示子节点帧动画(is_frame=1时使用)
    Boo::Node2D* _m_trailNode;
    Boo::UISprite* _m_trail;
    float _m_trailTailX = -30.0f;

    float _m_speed;         // 飞行速度(像素/秒，来自技能配置)
    float _m_maxFlyDist;    // 从发射点计算的最大飞行距离
    float _m_hitRange;      // 命中判定距离
    int   _m_damage;        // 造成伤害(取攻击者当前攻击力)
    EPlayerAttackSource _m_type;     // 技能箭类型(主=命中触发属性，附=分裂等衍生不触发)

    float _m_startX;        // 发射点X(首帧记录，之后固定)
    float _m_startY;        // 发射点Y(首帧记录，之后固定)
    float _m_progress;      // 弦向进度u(0~1，按弦长折算飞行距离)
    bool  _m_launched;      // 是否已记录发射点
    int _m_trailDelayFrames = 2;

    bool  _m_straight;       // 直线飞行模式(主箭/双发副箭：锁定朝向不追踪)
    bool  _m_hasDirOverride; // 是否有外部指定方向(双发副箭与主箭平行同向)
    float _m_ovDirX;         // 指定方向X(单位向量)
    float _m_ovDirY;         // 指定方向Y(单位向量)

    bool  _m_pierce;        // 穿透模式(穿透技能主箭：直线飞行多目标命中)
    float _m_pierceMaxDist; // 穿透地图坐标边界半宽/半高（1000）
    float _m_dirX;          // 直线飞行方向X(发射时锁定，单位向量)
    float _m_dirY;          // 直线飞行方向Y(发射时锁定，单位向量)
    std::set<GameMonster*> _m_hitMonsters; // 穿透模式已命中怪物(每只只结算一次)
};

REGISTER_COMPONENT(GamePlayerSkill, "GamePlayerSkill")

#endif // GAME_PLAYER_SKILL_H
