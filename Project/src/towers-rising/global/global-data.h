#ifndef GLOBAL_DATA_H
#define GLOBAL_DATA_H

#include <string>
#include <unordered_map>
#include <vector>
#include "global-config.h"

struct UserUpgrade { int level, powerBefore, powerAfter, rewardGold; };
struct ElementUpgrade {
    bool applied = false;
    int powerBefore = 0, powerAfter = 0;
    std::vector<RewardItem> rewards;
};

struct RewardItem;

/**
 * @brief 全局游戏数据（玩家与家园元素数值）
 */
class GlobalData
{
public:
    // ----- 玩家数据 -----
    static std::string playerName; // 玩家名称

    // 启动时读取一次；缺失/无效的缓存回退到代码默认值。
    static void loadPlayerData();
    static void loadTitleData(); // 配置加载后调用
    static int getTitleId();
    static bool isTitleUnlocked(int id);
    static bool unlockTitle(int id);
    static bool equipTitle(int id);
    // 武器解锁：默认解锁状态读取Weapon表，并持久化到 weaponUnlocked_<id>
    static bool isWeaponUnlocked(int id);
    static void unlockWeapon(int id);
    // 只清空本地存储及存档快照；默认值由重新进入LoadScene后加载。
    static void resetLocalCache();

    // 玩家基础属性：通过set修改，数值变化后立即写本地缓存。
    static int getPlayerLevel() { return playerLevel; }
    static int getPlayerExp() { return playerExp; }
    static int getCombatPower() { return combatPower; }
    static int getPlayerHp() { return playerHp; }
    static int getMoveSpeed() { return moveSpeed; }
    static float getAttackCd() { return attackCd; }
    static int getPlayerGold() { return playerGold; }
    static int getPlayerStamina() { return playerStamina; }
    static float getDodgeRate() { return dodgeRate; }
    static float getCritRate() { return critRate; }
    static void setPlayerLevel(int value);
    static void setPlayerExp(int value);
    static void setCombatPower(int value);
    static void setPlayerHp(int value);
    static void setMoveSpeed(int value);
    static void setAttackCd(float value);
    static void setPlayerGold(int value);
    static void setPlayerStamina(int value);
    static void setDodgeRate(float value);
    static void setCritRate(float value);

    // ----- 属性加成记录 -----
    // 战力/血量/攻速/移速的GlobalData记录均为基础值，所有加成在基础值之上叠加。
    // 角色/武器/称号加成记录：进入对局初始化角色/武器/称号时，从Player/Weapon/Title配表读取加成值赋值到这里
    // (均为基于基础值的加成比例，如0.2表示基础值+20%；攻速加成表示基础攻击CD缩短该比例)。
    static double getRoleAttackAdd() { return roleAttackAdd; }
    static double getRoleHpAdd() { return roleHpAdd; }
    static double getRoleAttackSpeedAdd() { return roleAttackSpeedAdd; }
    static double getRoleMoveSpeedAdd() { return roleMoveSpeedAdd; }
    static double getRoleDodgeAdd() { return roleDodgeAdd; }
    static double getRoleCritAdd() { return roleCritAdd; }
    static double getWeaponAttackAdd() { return weaponAttackAdd; }
    static double getWeaponHpAdd() { return weaponHpAdd; }
    static double getWeaponAttackSpeedAdd() { return weaponAttackSpeedAdd; }
    static double getWeaponMoveSpeedAdd() { return weaponMoveSpeedAdd; }
    static double getWeaponDodgeAdd() { return weaponDodgeAdd; }
    static double getWeaponCritAdd() { return weaponCritAdd; }
    static double getTitleAttackAdd() { return titleAttackAdd; }
    static double getTitleHpAdd() { return titleHpAdd; }
    static double getTitleAttackSpeedAdd() { return titleAttackSpeedAdd; }
    static double getTitleMoveSpeedAdd() { return titleMoveSpeedAdd; }
    static double getTitleDodgeAdd() { return titleDodgeAdd; }
    static double getTitleCritAdd() { return titleCritAdd; }


    /**
     * @brief 赋值角色加成记录(初始化角色时调用，取Player表加成值)
     * @param attackAdd 战力加成比例
     * @param hpAdd 血量加成比例
     * @param attackSpeedAdd 攻速加成比例
     * @param moveSpeedAdd 移速加成比例
     * @param dodgeAdd 闪避加成(概率直接相加，默认0)
     * @param critAdd 暴击加成(概率直接相加，默认0)
     */
    static void setRoleBonus(double attackAdd, double hpAdd, double attackSpeedAdd, double moveSpeedAdd,
                             double dodgeAdd = 0.0f, double critAdd = 0.0f);

    /**
     * @brief 赋值武器加成记录(初始化武器时调用，取Weapon表加成值)
     */
    static void setWeaponBonus(double attackAdd, double hpAdd, double attackSpeedAdd, double moveSpeedAdd,
                               double dodgeAdd = 0.0f, double critAdd = 0.0f);
    /**
     * @brief 赋值称号加成记录(初始化称号时调用，取Title表加成值)
     */
    static void setTitleBonus(double attackAdd, double hpAdd, double attackSpeedAdd, double moveSpeedAdd,
                              double dodgeAdd = 0.0f, double critAdd = 0.0f);
    /**
     * @brief 按当前使用角色/武器/称号从Player/Weapon/Title配表刷新加成记录
     * (主界面显示加成值时调用，与对局initRole/initWeapon的赋值来源一致)
     */
    static void refreshBonusRecords();
    static void refreshTitleBonus(); // 从当前已装备、已解锁称号读取；无有效称号时清零

    // ----- 最终值(基础值叠加所有加成来源后向上取整) -----
    // 战力/血量/移速 = 基础值×(1+角色加成+武器加成+称号加成+局内加成)向上取整；
    // 射速按基础 CD 线性缩短，保留计算精度；本局修正只通过 calculateStats 的 run 参数传入。
    static CombatStats calculateStats(const StatBonus& run = {}, int buffId = 0);
    static int getFinalCombatPower();
    static int getFinalPlayerHp();
    static int getFinalMoveSpeed();
    static float getFinalAttackCd();
    // 长期装备预览概率；本局实际概率由 calculateStats(run, buffId) 统一计算。
    static float getFinalDodge();
    static float getFinalCrit();

    // 建筑等级及音频开关在启动时读取，后续修改立即保存。
    static void loadBuildingData();
    static void loadAudioSettings();
    static bool isBgmOn() { return bgmOn; }
    static bool isSfxOn() { return sfxOn; }
    static void setBgmOn(bool value);
    static void setSfxOn(bool value);

    // ----- 签到 -----
    static int signinDay;        // 签到天数(1~7=当前可领取天,8=本轮7天已领完)
    static long long signinTime; // 最近签到时间(当天0点毫秒数,本地缓存按字符串存取)

    // ----- 任务 -----
    static long long taskTime;          // 任务刷新时间戳(最近刷新当天0点毫秒数,本地缓存按字符串存取)
    static int taskKillTier;            // 已领取击杀任务档数，目标与总档数读取TaskConfig
    static int taskKillCount;           // 今日累积击杀怪物数量(每日任务，新的一天重置)
    static long long totalMonsterKills; // 永久累计击杀数，不随任务跨天或对局重置
    static int taskLoginClaimed;        // 登陆任务已领取天数(0~7，7=整条任务完成不再显示)
    static int taskLoginDays;           // 累积登陆天数(默认1，每次检测到新的一天+1)

    /**
     * @brief 从本地缓存读取任务数据(游戏启动load场景调用，即"每次登陆"检测一次)：
     * 检测新的一天(当天0点-上次刷新时间>=1天)：
     * 每日击杀任务重置默认值(档次0/击杀0)，累积登陆天数+1，更新时间戳后写回缓存
     */
    static void loadTaskData();

    /**
     * @brief 任务数据写回本地缓存(档次/击杀/已领取天数变更后调用)
     */
    static void saveTaskData();

    /**
     * @brief 累积击杀怪物数量+1并写回本地缓存(战斗中怪物死亡时调用)
     */
    static void addTaskKill();

    // ----- 对局 -----
    static int gameLevel;                // 当前关卡（本地缓存，levels数组下标，0开始）
    static void setGameLevel(int value); // 通关推进时立即保存；不要直接修改 gameLevel
    static int playerRoleId;             // 玩家角色id(从表获取默认值，随本地缓存 role_use 持久化)
    static int playerWeaponId;           // 玩家武器id(从表获取默认值，随本地缓存 weapon_use 持久化)

    /**
     * @brief 初始化武器数据(游戏打开时调用一次，须在配置表加载后)
     * 读取 weapon_use 作为当前使用武器(默认选用首个已激活武器，无效或未激活选择会回退并写回缓存)
     */
    static void initWeaponData();

    /**
     * @brief 保存当前使用武器(更新 playerWeaponId 并写 weapon_use 缓存)
     */
    static void saveWeaponUse(int weaponId);

    /**
     * @brief 通过元素名称获取等级
     * @param name 元素名称("Home"/"Farm"/"Bamboo"/"Kitchen"/"Willow"/"AppleTree"/"Walnut"/"WarriorCamp"/"ArcherCamp")
     * @return 对应等级，未匹配返回-1
     */
    static int getElementLevel(const std::string &name);

    /**
     * @brief 通过元素名称设置等级
     * @param name 元素名称(同getElementLevel)
     * @param level 要设置的等级
     */
    static void setElementLevel(const std::string &name, int level);

    // ----- 建筑金币产出 -----
    // 产出型元素(Farm/Bamboo/Kitchen/Willow/AppleTree/Walnut)按本地缓存的时间戳
    // 持续累积金币：可领数 = floor(经过秒数 / output_cd)，封顶 output_max；
    // 领取后时间戳重置为当前时刻(从0重新累积)。时间戳随本地缓存持久化，
    // 离线期间同样累积(封顶为止)。
    /**
     * @brief 从本地缓存读取各产出元素的累积起始时间戳(游戏打开时调用一次，
     * 缓存缺失/非法时默认当前时刻，即从0开始累积)
     */
    static void loadOutputData();

    /**
     * @brief 全部产出型建筑名(Home/Kitchen/Farm/Bamboo/Willow/AppleTree/Walnut)
     */
    static const std::vector<std::string> &getOutputElementNames();

    /**
     * @brief 当前可领取的产出金币数(向下取整并封顶；未解锁/无配置返回0)
     */
    static int getOutputCoin(const std::string &name);

    /**
     * @brief 领取产出金币：入账时间戳重置为当前时刻并写回缓存
     * @return 领取数量(无可领取返回0)
     */
    static int claimOutputCoin(const std::string &name);

    // ----- 签到 -----
    /**
     * @brief 从本地缓存读取签到数据(游戏打开时调用一次)
     * 天数默认1；时间默认昨天0点(首次启动当天即视为可签到)
     */
    static void loadSignInData();

    /**
     * @brief 签到数据写回本地缓存(天数/时间变更后调用)
     */
    static void saveSignInData();

    /**
     * @brief 当天0点毫秒数(本地时区)
     */
    static long long getTodayZeroMs();

    /**
     * @brief 今天是否可签到(当天0点-上次签到时间>=1天，即已跨天)
     * @return true 可签到
     */
    static bool isSigninClaimable();

    // ----- 角色 -----
    /**
     * @brief 初始化角色数据(游戏打开时调用一次)
     * 首次启动为配置中每个角色id写入配表default_unlocked值；
     * 读取 role_use 作为当前使用角色(默认首个已激活角色，无效或未激活选择会回退并写回缓存)
     */
    static void initRoleData();

    /**
     * @brief 角色是否已解锁(读 role_<id> 缓存，1=解锁，0/不存在=未解锁)
     * 默认值读取Player表的default_unlocked列
     * @return true 已解锁
     */
    static bool isRoleUnlocked(int roleId);

    /**
     * @brief 解锁指定角色(写 role_<id>=1)
     */
    static void unlockRole(int roleId);

    /**
     * @brief 保存当前使用角色(更新 playerRoleId 并写 role_use 缓存)
     */
    static void saveRoleUse(int roleId);

    // ----- 角色碎片 -----
    /**
     * @brief 读取角色碎片数量(读 role_frag_<id> 缓存，默认0)
     */
    static int getRoleFragment(int roleId);

    /**
     * @brief 增减角色碎片数量并写回缓存(delta可为负，下限0)
     * @return 增减后的碎片数量
     */
    static int addRoleFragment(int roleId, int delta);
    static int getWeaponFragments(); // 通用武器碎片，缓存键 weapon_frag
    static int addWeaponFragments(int delta);
    static std::vector<RewardItem> grantRewards(const std::vector<RewardItem>& rewards);
    static int getBattleExpReward(int level);
    static bool settleBattle(const std::string& battleId, int level, bool win, int& unlockedTitleId);
    static bool tryUnlockWeapon(int id);
    static bool tryUnlockRole(int id);
    static bool canUpgradeElement(const std::string& name);
    static ElementUpgrade tryUpgradeElement(const std::string& name, int fromLevel);
    static std::vector<UserUpgrade> collectLevelUps();
    static std::vector<RewardItem> claimSignIn(int day);
    static std::vector<RewardItem> claimTask(int taskId);
    static bool grantReward(const RewardItem &reward); // 直接入账并缓存；不弹出奖励界面

private:
    static int playerLevel;   // 玩家等级，默认0(显示Lv.1)
    static int playerExp;     // 当前经验，默认0
    static int combatPower;   // 基础战力，默认5
    static int playerHp;      // 基础生命值，默认60
    static int moveSpeed;     // 基础移速，默认180
    static float attackCd;    // 基础攻击冷却秒数，默认0.5
    static int playerGold;    // 金币，默认100
    static int playerStamina; // 体力，默认20
    static float dodgeRate;   // 基础闪避概率，默认0.1(10%)
    static float critRate;    // 基础暴击概率，默认0.1(10%)
    static bool bgmOn;        // 背景音乐开关，默认开启
    static bool sfxOn;        // 音效开关，默认开启

    // 长期装备加成记录；本局修正由 GamePlayer 持有，不写入全局或存档。
    static double roleAttackAdd;        // 角色战力加成
    static double roleHpAdd;            // 角色血量加成
    static double roleAttackSpeedAdd;   // 角色攻速加成
    static double roleMoveSpeedAdd;     // 角色移速加成
    static double roleDodgeAdd;         // 角色闪避加成(概率直接相加)
    static double roleCritAdd;          // 角色暴击加成(概率直接相加)
    static double weaponAttackAdd;      // 武器战力加成
    static double weaponHpAdd;          // 武器血量加成
    static double weaponAttackSpeedAdd; // 武器攻速加成
    static double weaponMoveSpeedAdd;   // 武器移速加成
    static double weaponDodgeAdd;       // 武器闪避加成(概率直接相加)
    static double weaponCritAdd;        // 武器暴击加成(概率直接相加)
    static double titleAttackAdd;
    static double titleHpAdd;
    static double titleAttackSpeedAdd;
    static double titleMoveSpeedAdd;
    static double titleDodgeAdd;
    static double titleCritAdd;

    static int homeLevel;        // 家园等级(墙体+主屋共用)，默认0
    static int farmLevel;        // 农场，默认0
    static int bambooLevel;      // 竹林，默认0
    static int kitchenLevel;     // 厨房，默认0
    static int willowLevel;      // 柳树，默认0
    static int appleTreeLevel;   // 苹果树，默认0
    static int walnutLevel;      // 核桃树，默认0
    static int warriorCampLevel; // 战士营，默认-1未解锁
    static int archerCampLevel;  // 弓箭营地，默认-1未解锁
    static int *elementLevelValue(const std::string &name);

    /**
     * @brief 角色解锁状态的本地缓存key("role_" + roleId)
     */
    static std::string roleLocalKey(int roleId);

    /**
     * @brief 角色碎片数量的本地缓存key("role_frag_" + roleId)
     */
    static std::string roleFragmentLocalKey(int roleId);

    /**
     * @brief 产出元素累积起始时间戳的本地缓存key("output_time_" + 元素名，按字符串存取)
     */
    static std::string outputTimeLocalKey(const std::string &name);

    // 各产出元素的累积起始时间戳(毫秒，loadOutputData初始化)
    static std::unordered_map<std::string, long long> s_outputTimes;
};

#endif // GLOBAL_DATA_H
