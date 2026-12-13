#ifndef GAME_MAP_H
#define GAME_MAP_H
#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>
#include <vector>
#include <map>
#include <utility>
#include <cmath>
#include <functional>
#include "base/game-object-type.h"
#include "../../global/global-config.h"

namespace Boo {
    class Node;
    class Node2D;
    class UISprite;
}

class GameActor;
class GameMonster;
class GameUILifeBar;
class EfMonsterHit;
class EfExpBall;
class GameUILifeSubNum;
#include "player/game-player-skill.h" // EPlayerAttackSource(技能箭类型，spawnSkill参数)

/**
 * @brief Game场景地图组件
 * 绑定在 ndMap 节点上，负责按关卡数据(level-data.json)构建场景：
 * bg背景节点 → root节点(玩家/怪物/建筑物，动态层级) → top节点(顶层预留)，
 * 接收虚拟摇杆状态并传递给玩家组件，通过 setOffset 移动地图，
 * 使玩家始终保持在屏幕中心。
 * OnAwake仅注册，由GameLoad加载资源后初始化地图，
 * GameLoad调用init构建场景，GameMgr调用startWave按回合开始刷怪
 * (每回合开始前由GameMgr弹出加成选择界面)。
 */
class GameMap : public Boo::Component {
public:
    GameMap(std::string name, Boo::Node* node, std::string uuid = "");
    ~GameMap() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 初始化场景(由GameLoad在资源加载完成后调用)：
     * 构建bg/root/top结构，创建玩家与建筑物，记录出生点与波次数据(不开始刷怪)
     */
    void init();

    /**
     * @brief 获取锁定玩家的地图偏移(玩家处于屏幕中心时的offset值，已钳制在可视范围)
     */
    void getLockPlayerOffset(float& outX, float& outY);

    /**
     * @brief 进入游戏过场(由GameLoad隐藏加载页后调用)：
     * 以1秒移动1000像素的速度将地图从当前偏移移到锁定玩家的偏移(带钳制)，
     * 到达后过场结束(移动时长可能小于duration)
     * @param duration 参考时长(秒，用于计算镜头移动速度)
     */
    void enterGame(float duration, std::function<void()> callback = nullptr);

    /**
     * @brief 开始指定回合的刷怪(由GameMgr在加成选择确认后调用)：
     * 沿用本局种类并递增数量，同种固定出生点、周围160半径散布，首领单独追加
     * @param waveIndex 波次下标(0开始，回合数-1)
     */
    void startWave(int waveIndex);

    /**
     * @brief 当前波是否出生完毕(队列全部出生)
     */
    bool isWaveSpawnFinished() const { return _m_spawnStarted && _m_spawnedCount >= (int)_m_spawnQueue.size(); }

    /**
     * @brief 当前关卡波次总数(level-data.json waves数组长度)
     */
    int getWaveCount() const { return (int)_m_waves.size(); }
    int getRemainingMonsterCount() const;

    /**
     * @brief 怪物死亡通知(由GameMonster::_onDeath调用)：
     * 从所属出生点的存活列表移除，该出生点怪物全部死亡时移除其引导线
     * @param monster 死亡的怪物(出生时已登记所属出生点)
     */
    void onMonsterDead(GameMonster* monster);

    /**
     * @brief 设置地图偏移(像素，世界坐标)，用于玩家居中跟随
     * @param x 地图X偏移
     * @param y 地图Y偏移
     */
    void setOffset(float x, float y);
    bool isJudgmentActive() const { return _m_judgmentPhase != JudgmentPhase::Inactive; }
    bool isJudgmentSlow() const;
    bool isJudgmentStarting() const {
        return _m_judgmentPhase == JudgmentPhase::Follow && _m_judgmentFirstFrame;
    }
    bool isJudgmentTarget(const GameMonster* monster) const { return monster == _m_judgmentTarget; }
    void beginJudgment(Boo::Node2D* arrow, GameMonster* target);
    void finishJudgmentArrow(Boo::Node2D* arrow, bool hit);
    void updateJudgmentCamera(float realDelta);

    /**
     * @brief 接收虚拟摇杆状态变化，更新玩家移动状态
     * @param offsetX 方向X(-1~1，右为正；松开为0)
     * @param offsetY 方向Y(-1~1，上为正；松开为0)
     */
    void onJoystickChanged(float offsetX, float offsetY);

    /**
     * @brief 获取当前地图偏移X
     */
    float getViewZoom() const { return _m_judgmentZoom; }
    float getOffsetX() const { return _m_offsetX; }

    /**
     * @brief 获取当前地图偏移Y
     */
    float getOffsetY() const { return _m_offsetY; }

    /**
     * @brief 获取top节点(顶层，技能箭/特效挂载层，子节点用世界坐标)
     */
    Boo::Node2D* getTopNode() const { return _m_topNode; }

    /**
     * @brief 统一创建武器发射物入口
     * @param weaponId 武器配置ID
     * @param attacker 攻击者(战斗单位)
     * @param target 目标怪物
     * @param startX 起始位置X(世界坐标，如武器中心点；NAN表示用攻击者位置)
     * @param startY 起始位置Y(世界坐标，NAN表示用攻击者位置)
     * @return 技能箭组件(未知武器id或创建失败返回nullptr，调用方可继续设置如直线方向)
     */
    GamePlayerSkill* spawnSkill(int weaponId, const SkillConfig* skill, GameActor* attacker, GameMonster* target,
                    float startX = NAN, float startY = NAN,
                    int damageOverride = -1, float sizeScale = 1.0f,
                    EPlayerAttackSource type = EPlayerAttackSource::Main);

    /**
     * @brief 创建技能箭节点：作为top子节点，挂载GamePlayerSkill组件并初始化
     * 主攻击箭启用直线飞行(攻击瞬间锁定朝向，不追踪目标)
     * @param skillId 技能id
     * @param attacker 攻击者(战斗单位)
     * @param target 目标怪物
     * @param startX 起始位置X(世界坐标，如武器中心点；NAN表示用攻击者位置)
     * @param startY 起始位置Y(世界坐标，NAN表示用攻击者位置)
     * @return 技能箭组件(失败返回nullptr)
     */
    GamePlayerSkill* spawnArrowSkill(const SkillConfig* skill, GameActor* attacker, GameMonster* target,
                         float startX = NAN, float startY = NAN,
                         int damageOverride = -1, float sizeScale = 1.0f,
                         EPlayerAttackSource type = EPlayerAttackSource::Main);

    /**
     * @brief 创建受击特效入口(对象池复用)
     * 优先查找未播放中的特效复用；找不到时创建新的特效节点(top子节点，挂EfMonsterHit)。
     * 特效节点常驻不销毁，播放完毕由组件置为未播放状态等待下次复用。
     * @param x 位置X(世界坐标)
     * @param y 位置Y(世界坐标)
     * @param type 实体类型(玩家/怪物/建筑，后续可按类型分发不同特效)
     * @param buffId 攻击者携带的属性id(决定粒子颜色，0为默认黑色)
     */
    void spawnHitEffect(float x, float y, EObjectType type, int buffId = 0);

    /**
     * @brief 怪物掉血显示深黑色数字，暴击附带文字；其他生命变化沿用数字，向上飘动后销毁
     * @param x 位置X(世界坐标)
     * @param y 位置Y(世界坐标)
     * @param value 数值(掉血/加血)
     * @param type 被作用目标类型(决定颜色)
     * @param add true=加血(+N)，false=掉血(-N)
     * @param crit true=暴击掉血，数值前显示"暴击"文字
     */
    void spawnRecoveryBeams(float x, float y);
    void triggerWindWave(float x, float y, float directionX, float directionY);
    void spawnLifeHint(float x, float y, int value, EObjectType type, bool add = false, bool crit = false, bool dodge = false);

    /**
     * @brief 创建经验球掉落(怪物死亡时调用)：每球从(x,y)向上弹出后
     * 落至偏左/偏右一点的位置静止；波清/结算前由flyAllExpBalls统一飞向玩家
     * @param x/y 怪物销毁位置(世界坐标)
     * @param count 掉落数量(每只怪物随机1~2个)
     */
    void spawnExpBalls(float x, float y, int count, const RewardItem& extraReward = {});

    /**
     * @brief 场上所有经验球开始飞向玩家(0.3~1.0秒内到达，到达后销毁)
     * 由GameMgr波清后/GameBuild失败结算前触发
     */
    void flyAllExpBalls();

    /**
     * @brief 场上是否还有经验球(未销毁)
     * GameMgr推进下一波/结算、GameBuild弹失败结算前需等经验球全部收取
     */
    bool hasExpBalls() const { return !_m_expBalls.empty(); }

    /**
     * @brief 从经验球列表移除(球到达玩家销毁时由EfExpBall::OnDestroy回调)
     */
    void removeExpBall(EfExpBall* ball);

private:
    // 怪物出生记录(由波次数据构建：同出生点第n只delay=n*0.4，出生位置出生点50半径内随机)
    struct MonsterSpawn {
        int monsterId;      // 怪物id
        std::string nest;   // 所属出生点名(引导线归属)
        float x;            // 出生坐标X
        float y;            // 出生坐标Y
        float delay;        // 出生延迟(秒)
        int hpOverride;     // 本次实例生命，来自波次预算
        int atkOverride;    // 本次实例攻击，来自波次预算
    };

    void _loadLevel();                              // 加载关卡数据(GlobalData::gameLevel对应levels下标)并构建场景
    enum class JudgmentPhase { Inactive, Follow, Impact, Return };
    JudgmentPhase _m_judgmentPhase = JudgmentPhase::Inactive;
    Boo::Node2D* _m_judgmentArrow = nullptr;
    GameMonster* _m_judgmentTarget = nullptr;
    bool _m_judgmentFirstFrame = false;
    float _m_judgmentElapsed = 0;
    float _m_judgmentFromX = 0;
    float _m_judgmentFromY = 0;
    float _m_judgmentZoom = 1.0f;
    float _m_judgmentFromZoom = 1.0f;
    void _applyJudgmentView(float x, float y, float zoom);
    void _applyOffset(float x, float y);

    void _clampOffset(float& x, float& y, float zoom = 1.0f); // 地图偏移钳制到可视范围(地图不出屏幕，缩放时可视半宽按zoom折算)
    void _createBgNode(float width, float height);  // 创建背景节点(尺寸来自level-data bg)
    void _createGuideNode();                        // 创建引导层节点(bg与root之间，怪物引导箭头挂载层)
    void _createRootNode();                         // 创建root节点(玩家/怪物/建筑物，动态层级)
    void _createDropNode();                         // root下方的独立掉落层，共用地图坐标
    void _createTopNode();                          // 创建top节点(顶层预留)
    void _createPlayerNode(float x, float y);       // 创建玩家节点(位置来自level-data player)
    void _createBuildNode(float x, float y, float width, float height); // 创建建筑节点(level-data home)
    GameUILifeBar* _createLifeBar(Boo::Node2D* owner, bool green); // 创建生命条(top子节点，默认隐藏)
    void _buildWaveQueue(int waveIndex);            // 随机种类与出生点，按波次预算构建队列
    void _spawnMonster(const MonsterSpawn& sp);     // 出生一只怪物(登记所属出生点，首次出生创建引导线)
    void _createGuideForNest(const std::string& nest, float sx, float sy); // 创建出生点→建筑物引导线(已存在则跳过)
    void _destroyGuideForNest(const std::string& nest); // 移除出生点引导线(该点怪物全部死亡时)
    void _updateGuideAnim(float deltaTime);         // 引导箭头动画：缩放沿路径递增脉动(提示流向建筑物)

    Boo::Node2D* _m_node;        // 地图节点
    Boo::Node2D* _m_bgNode;      // 背景节点
    Boo::Node2D* _m_rootNode;    // root节点(玩家/怪物/建筑物)
    Boo::Node2D* _m_dropNode;    // root之前绘制的掉落层，不参与实体Y排序
    Boo::Node2D* _m_topNode;     // top节点(顶层预留)
    Boo::Node2D* _m_playerNode;  // 玩家节点
    float _m_offsetX;            // 当前偏移X
    float _m_offsetY;            // 当前偏移Y

    bool _m_initialized = false;
    std::function<void()> _m_enterCallback;
    bool _m_enterPlaying;        // 进入游戏过场中
    float _m_enterSpeed;         // 过场移动速度(像素/秒)
    float _m_enterFromX;         // 过场起始offset X
    float _m_enterFromY;         // 过场起始offset Y
    float _m_enterToX;           // 过场目标offset X(锁定玩家)
    float _m_enterToY;           // 过场目标offset Y

    // 关卡数据(level-data.json)
    std::map<std::string, std::pair<float, float>> _m_nestPos; // 出生点名 → 坐标
    std::map<int,int> _m_monsterGroups; // 怪物ID → 本波基础怪物数量
    std::map<int,std::string> _m_monsterNests; // 怪物ID → 本局固定出生点
    std::vector<LevelDataWave> _m_waves; // 每波数量、基础怪物生命、首领数量
    int _m_waveIndex;            // 当前波次下标(0开始，-1未开始)
    float _m_mapHalfW;           // 地图半宽(钳制用，来自bg尺寸)
    float _m_mapHalfH;           // 地图半高(钳制用，来自bg尺寸)

    std::vector<MonsterSpawn> _m_spawnQueue; // 当前波出生队列(按delay升序)
    float _m_spawnTimer;                     // 出生计时器(秒)
    int _m_spawnedCount;                     // 已出生数量
    bool _m_spawnStarted;                    // 是否已开始刷怪(startWave后Update才开始出生)

    // 怪物引导箭头(按出生点一条线：出生点→建筑物，随该点怪物出生创建/全部死亡移除)
    // 单个出生点的引导线：箭头节点与各箭头沿路径的相位(索引，用于波传播)
    struct NestGuide {
        std::vector<Boo::Node2D*> arrows; // 箭头节点(路径上每50像素一个)
        std::vector<float> phases;        // 各箭头相位
    };
    Boo::Node2D* _m_guideNode;                    // 引导层节点(bg之上root之下)
    std::map<std::string, NestGuide> _m_nestGuides;      // 出生点名 → 引导线(存在即显示中)
    std::map<std::string, std::vector<GameMonster*>> _m_nestMonsters; // 出生点名 → 存活怪物
    std::map<GameMonster*, std::string> _m_monsterNest;  // 怪物 → 所属出生点(死亡时反查)
    float _m_guideTime;                           // 引导动画计时(秒)
    float _m_homeX;                               // 建筑物坐标X(引导终点)
    float _m_homeY;                               // 建筑物坐标Y(引导终点)

    struct RecoveryBeam {
        Boo::Node2D* node;
        EObjectType recipient;
        float fromX;
        float fromY;
        float elapsed = 0.0f;
    };
    struct WindWave {
        Boo::Node2D* node;
        Boo::UISprite* sprite;
        float elapsed = 0.0f;
    };
    void _updateBuffEffects(float deltaTime);
    std::vector<RecoveryBeam> _m_recoveryBeams;
    std::vector<WindWave> _m_windWaves;

    std::vector<EfMonsterHit*> _m_hitEffects; // 受击特效对象池(常驻不销毁，复用未播放的)
    std::vector<EfExpBall*> _m_expBalls;      // 场上经验球列表(EfExpBall销毁时自行移除)
};

REGISTER_COMPONENT(GameMap, "GameMap")

#endif // GAME_MAP_H
