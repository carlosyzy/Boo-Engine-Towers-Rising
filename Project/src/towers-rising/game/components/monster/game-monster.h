#ifndef GAME_MONSTER_H
#define GAME_MONSTER_H
#include "core/component/component-register.h"
#include <string>
#include <vector>
#include "../base/game-actor.h"

namespace Boo {
    class Node;
    class Node2D;
    class UISprite;
    class AtlasAsset;
}

class UIFrameAnimation;
class GameUILifeBar;

/**
 * @brief Game场景怪物组件(继承自GameActor)
 * 本身无UISprite，负责控制一个显示子节点(绑定UISprite与帧动画组件)。
 * 怪物节点大小与显示子节点大小一致；
 * init(id) 根据怪物id读取怪物配置，初始化数值属性、尺寸与行走/攻击动画。
 */
class GameMonster : public GameActor {
public:
    GameMonster(std::string name, Boo::Node* node, std::string uuid = "");
    ~GameMonster() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 初始化怪物：按怪物id读取怪物配置，初始化数值属性、尺寸与动画
     * @param id 怪物id(如2000小怪/2018 BOSS)
     * @param lifeBar 生命条组件(top节点下，怪物红色，首次受击显示)
     * @param hpOverride 本实例分得的生命预算，必须大于0
     * @param atkOverride 本实例分得的攻击预算，必须大于0
     */
    void init(int id, GameUILifeBar* lifeBar, int hpOverride, int atkOverride);

    /**
     * @brief 遭受攻击(重写：结算伤害后附加受击击退)
     * 基类结算伤害/属性/飘字后，存活时沿攻击者->怪物方向快速后退约10px
     * (速度线性衰减，持续0.12秒；死亡不击退)
     */
    void beAttack(int damage, GameActor* attacker = nullptr, bool applyAttackerBuffs = true, HitCrit crit = HitCrit::Roll, int extraBuffId = 0) override;

    void applyWindStun(float dx, float dy);

    /**
     * @brief 获取显示子节点
     */
    Boo::Node2D* getBodyNode() const { return _m_bodyNode; }

    /**
     * @brief 获取攻击范围(像素)
     */
    static constexpr float kBuildAttackDist = 150.0f;
    float getAttackRange() const { return _m_attackRange; }

    /**
     * @brief 播放指定帧动画(如行走、攻击)
     * @param frames 图片路径数组(按播放顺序)
     * @param interval 每帧间隔(秒)
     * @param loop 是否循环播放
     */
    void playAnimation(const std::vector<std::string>& frames, float interval, bool loop);

private:
    /**
     * @brief 死亡：标记死亡状态(基类beAttack已置_m_dead)、从entities数组移除、隐藏节点，
     * 延迟一段时间后才销毁节点，保证持有者(玩家/技能)在窗口内可安全检查isAlive()并解除引用
     */
    void _onDeath() override;

    // 怪物AI状态
    enum class EMonsterState {
        Standing, // 主屋已摧毁
        Chase,  // 追踪目标
        Attack, // 攻击中(停止移动，攻击动画播放期间)
    };

    // 攻击目标类型
    enum class EMonsterTargetType {
        Player, // 玩家
        Build,  // 建筑物(home主屋)
    };

    void _buildFrameList(const std::string& base, int count, std::vector<std::string>& out);
    void _createBody();
    void _startAttack();
    void _dealAttack();
    void _updateWindStun(float deltaTime);

    bool _m_weakened = false;
    Boo::Node2D* _m_stunMark = nullptr;
    float _m_stunRemaining = 0.0f;
    float _m_pushStartX = 0.0f;
    float _m_pushStartY = 0.0f;
    float _m_pushEndX = 0.0f;
    float _m_pushEndY = 0.0f;
    int _m_type = 0;
    float _m_maxAttackDistance = 0;
    float _m_attackCd = 0.8f;
    float _m_cooldown = 0;

    void _startWaterBubble();
    void _updateWaterBubble(float deltaTime);
    Boo::UISprite* _m_waterBubble = nullptr;
    float _m_waterBubbleOffsetX = 0.0f;
    float _m_waterBubbleOffsetY = 0.0f;
    float _m_waterBubbleElapsed = 0.0f;
    float _m_waterBubbleDuration = 0.0f;
    float _m_waterBubbleRemaining = 0.0f;
    float _m_waterTickElapsed = 0.0f;
    int _m_waterTickDamage = 0;
    int _m_waterBubbleFrame = -1;

    Boo::Node2D* _m_bodyNode;     // 显示子节点(Sprite + 帧动画)
    Boo::UISprite* _m_sprite;     // 怪物精灵
    UIFrameAnimation* _m_frameAnim; // 帧动画组件
    Boo::AtlasAsset* _m_animationAtlas = nullptr;
    bool _m_usesAtlas = false;

    std::vector<std::string> _m_walkFrames;   // 行走帧
    std::vector<std::string> _m_attackFrames; // 攻击帧
    float _m_walkInterval;          // 行走帧间隔(秒，来自配置)
    float _m_attackInterval;        // 攻击帧间隔(秒，来自配置)

    float _m_attackRange;                   // 攻击范围(像素)

    EMonsterState _m_state;       // 当前AI状态
    EMonsterTargetType _m_attackTargetType; // 本次攻击的目标类型(玩家/建筑)
    float _m_attackTimer;         // 当前攻击已持续(秒)
    float _m_attackDuration;      // 攻击动画总时长(秒)
    bool  _m_damageDealt;         // 本次攻击是否已造成伤害
    bool  _m_attackAnimPlaying;   // 当前是否在播放攻击动画(切回追踪时恢复行走动画)
    float _m_deadTimer;           // 死亡后已等待时间(秒，到0.3秒销毁节点与生命条)

    float _m_knockVX;             // 受击击退速度X(像素/秒，线性衰减)
    float _m_knockVY;             // 受击击退速度Y(像素/秒，线性衰减)
    float _m_knockTimer;          // 击退剩余时间(秒，>0时Update中应用击退位移)
};

REGISTER_COMPONENT(GameMonster, "GameMonster")

#endif // GAME_MONSTER_H
