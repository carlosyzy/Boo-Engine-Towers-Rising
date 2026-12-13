#ifndef GAME_ENTITY_H
#define GAME_ENTITY_H

#include <vector>
#include "../global/global-config.h"

class GameMap;
class GameLoad;
class GameMgr;
class GameUI;
class GamePlayer;
class GameMonster;
class GameBuild;

/**
 * @brief Game场景流程状态
 */
enum class EGameState {
    None,    // 初始状态
    Loading, // 资源加载/开屏中
    Enter,   // 开屏动画结束，进入游戏
    OpeningBuff, // 开局卷轴，战斗暂停
    ChoosingAddition, // 波间选卡，战斗暂停
    WaveClear, // 波清收取，战斗暂停
    Gaming,  // 游戏进行中(摇杆可用，开始刷怪)
    Paused,  // 手动暂停
    Result,  // 对局结算中(胜负已定，等待返回home)
};

/**
 * @brief 对局结果
 */
enum class EGameResult {
    None, // 无对局(未开始/已结算)
    Win,  // 胜利(击杀全部怪物)
    Lose, // 失败(建筑物被摧毁)
};

/**
 * @brief Game场景实体，持有场景内组件实例，供其他地方调用
 */
struct BattleReport {
    int level = 0;
    CombatStats player;
    long long kills = 0;
    long long criticalHits = 0;
    long long dodges = 0;
    long long playerDamageTaken = 0;
    long long buildingDamageTaken = 0;
};

class GameEntity {
public:
    static EGameState gameState;   // 当前流程状态(默认None，全局枚举EGameState)
    static EGameResult gameResult; // 对局结果(默认None)
    static int gameRound;          // 当前回合数(1开始，0=对局未开始；每回合对应一波怪物)

    // 已入账奖励的结算界面快照；进入主页后清空，不重复播放。
    static int rewardExp;          // 奖励经验
    static int rewardPower;        // 奖励战力
    static int rewardGold;         // 奖励金币
    static BattleReport battleReport;
    static std::vector<RewardItem> rewardItems; // 本局已到账的通关与拾取奖励，按ID汇总

    static GameLoad* gameLoad;
    static GameMgr* gameMgr;
    static GameMap* gameMap;       // game地图组件
    static GameUI* gameUI;         // game UI组件
    static GamePlayer* gamePlayer; // 玩家组件
    static GameBuild* gameBuild;   // 建筑物组件(home主屋)

    // 存放所有怪物的数组
    static std::vector<GameMonster*> gameMonsters;

    // 添加/移除怪物
    static void addMonster(GameMonster* monster);
    static void removeMonster(GameMonster* monster);

    static bool canSimulateCombat() {return gameState == EGameState::Gaming;}
    static bool canMovePlayer() {return gameState == EGameState::Gaming || gameState == EGameState::WaveClear;}

    /**
     * @brief 清空对局结果与奖励(home界面结算完成后调用)
     */
    static void clearResult();

    /**
     * @brief 重置对局状态(game场景销毁时调用)：状态None、清空怪物数组
     */
    static void resetGame();
};

#endif // GAME_ENTITY_H
