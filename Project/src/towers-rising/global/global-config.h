#ifndef GLOBAL_CONFIG_H
#define GLOBAL_CONFIG_H

#include <string>
#include <unordered_map>
#include <vector>
#include <random>
#include <map>
#include <array>

// 长期装备与本局修正共用的数据形状；不保存当前血量。
struct StatBonus {
    double attack = 0, hp = 0, moveSpeed = 0, attackSpeed = 0, dodge = 0, crit = 0, attackRange = 0;
};
struct CombatStats {
    StatBonus bonus;
    int attack = 0, maxHp = 0, moveSpeed = 0;
    float attackCd = 0, dodge = 0, crit = 0;
};

#include "config-ids.h"

// 基础奖励 ID 固定在代码中；角色碎片奖励 ID 与角色 ID 相同。
enum class EBaseRewardId {
    Gold = 1,
    Stamina = 2,
    Exp = 3,
    CombatPower = 4,
    RoleF_1002 = 1002,
    RoleF_1003 = 1003,
    WeaponF = 10000,
};

/**
 * @brief 属性特效颜色(受击粒子/箭拖尾共用)：按属性id取色
 * 灼烧朱砂/迟钝赭石/雷电藕紫/暴击哑金/索取松绿/净化靛青/灵动淡青，
 * 未绑定(0)或未知属性为默认黑色
 * @param attrId 属性id
 * @param r/g/b [out] 颜色分量(0~1)
 */
void getAttrEffectColor(int attrId, float& r, float& g, float& b);

// 玩家配置数据
struct UserConfig {
    int exp = 0;
    int reward_power = 0;
    int reward_gold = 0;
    int reward_stamina = 0;   // 升级奖励体力
};

// 关卡配置数据
struct LevelConfig {
    int rewardExp = 0;        // 通关奖励经验
    int rewardPower = 0;      // 通关奖励战力
    int rewardGold = 0;       // 通关奖励金币
    int recommendPower = 0;   // 推荐战力
    int basePower = 0;        // 仅通关、玩家升级与建筑升级推演得到的进场基础战力
};

// 家园(宅院)配置数据
struct HomeConfig {
    int requirePlayerLevel = 0; // 升级所需玩家显示等级(从1开始)
    int upgradeGold = 0;        // 升级消耗金币
    int rewardExp = 0;
    int rewardPower = 0;
    int rewardGold = 0;
    int rewardStamina = 0;      // 升级奖励体力
    int outputCd = 0;           // 每产出一枚金币所需秒数(<=0视为不产出)
    int outputMax = 0;          // 金币累积上限(达到后停止增长，领取后重新累积)
    std::string msg;            // 描述
};

// 家园元素配置数据
struct HomeElementConfig {
    int requireHomeLevel = 0;  // 升级所需宅院显示等级(从1开始)
    int upgradeGold = 0;       // 升级消耗金币
    int rewardExp = 0;
    int rewardPower = 0;
    int outputCd = 0;          // 每产出一枚金币所需秒数(<=0视为不产出)
    int outputMax = 0;         // 金币累积上限(达到后停止增长，领取后重新累积)
    int rewardStamina = 0;     // 升级奖励体力
    std::string msg;           // 描述
};

// 战斗玩家配置数据
struct CombatPlayerConfig {
    bool defaultUnlocked = false;
    int unlockFragment = 0;
    int unlockGold = 0;
    std::string name;                    // 角色名称
    double attackAdd = 0.0f;          // 战力加成比例(与Weapon表统一命名)
    double moveSpeedAdd = 0.0f;       // 移速加成比例
    double attackSpeedAdd = 0.0f;     // 射速加成比例
    double hpAdd = 0.0f;              // 血量加成比例
    double dodgeAdd = 0.0f;           // 闪避加成(概率直接相加，如0.03=+3%)
    double critAdd = 0.0f;            // 暴击加成(概率直接相加，如0.03=+3%)
    std::string frameIdleRes;      // 待机帧前缀，如images/player/1000/1000-atlas.atlas#idle_
    int frameIdleNum = 0;          // 待机帧数量
    float frameIdleInterval = 0.15f; // 待机帧间隔
    std::string frameWalkRes;      // 行走帧前缀，如images/player/1000/1000-atlas.atlas#walk_
    int frameWalkNum = 0;          // 行走帧数量
    float frameWalkInterval = 0.1f;  // 行走帧间隔
    float width = 0.0f;            // 节点宽
    float height = 0.0f;           // 节点高
    std::string icon;              // 头像资源引用：图片路径或atlas#frame(home按绑定角色显示)
};

// 技能配置数据(内嵌于武器，发射物参数)
struct SkillConfig {
    int moveSpeed = 0;             // 飞行速度(像素/秒)
    int isFrame = 0;               // 0:非序列帧(frame_res为图片路径) 1:序列帧(frame_res为目录)
    std::string frameRes;          // 图片路径/序列帧目录
    int frameNum = 0;              // 序列帧数量(is_frame=1时有效)
    float frameInterval = 0.1f;    // 序列帧间隔(秒，is_frame=1时有效)
    float width = 0.0f;            // 节点宽
    float height = 0.0f;           // 节点高
};

// 技能表配置数据(Skill表：分裂/穿透/双发等，对局内第二波前供玩家选择)
struct SkillTableConfig {
    std::string name;              // 技能名(分裂/穿透/双发)
    float value0 = 0.0f;           // 分散角度/穿透地图半边长/双发间距
    float value1 = 0.0f;           // 分散侧箭伤害比例
    float value2 = 0.0f;           // 参数2(分裂=范围)
    std::string msg;               // 描述
    std::string icon;              // 图标路径
};

// 武器配置数据
struct WeaponConfig {
    int buffId = 0;
    bool defaultUnlocked = false;
    int unlockFragment = 0;
    int unlockGold = 0;
    float anchorX = 0.5f;          // 弓弦在裁紧画布中的横向锚点
    std::string name;              // 武器名
    double attackAdd = 0.0f;        // 战力加成比例
    double hpAdd = 0.0f;            // 血量加成比例
    double dodgeAdd = 0.0f;         // 闪避加成(概率直接相加)
    double critAdd = 0.0f;          // 暴击加成(概率直接相加)
    double moveSpeedAdd = 0.0f;     // 移动速度加成比例
    double attackSpeedAdd = 0.0f;   // 射速加成比例
    float attackRange = 0.0f;      // 攻击范围(像素)
    std::string frameIdleRes;      // 武器贴图路径
    float width = 0.0f;            // 节点宽
    float height = 0.0f;           // 节点高
    SkillConfig skill;             // 内嵌技能参数(原Skill表，现随武器配置)
};

// 怪物配置数据
struct MonsterConfig {
    std::string skillRes; // Single projectile resource; empty for melee monsters.
    bool isBoss = false;          // 仅区分普通/首领种类，不代表等级或固定关卡
    float bodyWidth = 0, bodyHeight = 0; // 去除透明留白后的体型，用于碰撞
    int type = 0;
    float maxAttackDistance = 0.0f;
    float attackCd = 0.8f;
    int moveSpeed = 0;             // 移动速度(像素/秒)
    float attackRange = 0.0f;      // 攻击范围(像素)
    std::string frameWalkRes;      // 行走帧前缀，如images/monster/2000/2000-atlas.atlas#walk_
    int frameWalkNum = 0;          // 行走帧数量
    float frameWalkInterval = 0.08f;  // 行走帧间隔(秒)
    std::string frameAttackRes;    // 攻击帧前缀，如images/monster/2000/2000-atlas.atlas#attack_
    int frameAttackNum = 0;        // 攻击帧数量
    float frameAttackInterval = 0.1f; // 攻击帧间隔(秒)
    float width = 0.0f;            // 节点宽
    float height = 0.0f;           // 节点高
};

// Buff 展示与数值参数均来自 XLSX Buff 表，组件只执行行为与视觉表现。
struct BuffConfig {
    std::string name;              // Buff名
    std::string msg;               // 描述(值直接写死在文案中)
    std::string icon;              // 图标路径
    std::unordered_map<std::string, double> values;
};

struct AdditionConfig {
    std::string name, icon;
    double value = 0;
};

// level-data.json 怪物出生点
struct LevelDataNest {
    std::string nest;   // 出生点名(如Nest_0)
    int id = 0;         // 出生点id
    float x = 0.0f;     // X坐标(相对地图中心)
    float y = 0.0f;     // Y坐标(相对地图中心)
};

// 基础怪物固定数量；count含单独追加的首领，monsterHp为单只基础怪物生命。
inline constexpr std::array<int,10> basicWaveCounts = {6,9,12,15,18,21,24,27,30,35};
struct LevelDataWave {
    int number = 0; // 从1开始，第5波用于飞行类型补齐判定
    int count = 0, monsterHp = 0, bossCount = 0;
};

// 一次随机生成的怪物实例；基础怪物生命=推荐战力×2，攻击=玩家基础生命/10。
struct LevelDataMonster {
    int id = 0, hp = 0, attack = 0;
    bool isBoss = false;
};

// level-data.json 一关完整数据(关卡刷新唯一数据源)
struct LevelData {
    int level = 0;                      // 关卡id(=levels数组下标)
    std::string map;                    // 地图名(如Map0)
    std::string bgImg;                  // 背景图名
    float bgX = 0.0f, bgY = 0.0f;       // 背景位置
    float bgWidth = 0.0f, bgHeight = 0.0f; // 背景尺寸
    float homeX = 0.0f, homeY = 0.0f;   // 建筑物位置
    float homeWidth = 0.0f, homeHeight = 0.0f; // 建筑物尺寸
    float playerX = 0.0f, playerY = 0.0f;      // 玩家出生点
    float playerWidth = 0.0f, playerHeight = 0.0f; // 玩家尺寸
    std::vector<LevelDataNest> nests;
    std::vector<LevelDataWave> waves;

};

struct RewardItem {
    int id = 0;
    int num = 0;
};

struct TaskConfig {
    int id = 0, type = 0;
    std::string name;
    std::vector<int> targets;
    std::vector<RewardItem> rewards;
};

struct BaseRewardConfig {
    std::string name;
    std::string icon;
};

struct TitleConfig {
    bool defaultUnlocked = false;
    double attackAdd = 0, hpAdd = 0, moveSpeedAdd = 0, attackSpeedAdd = 0;
    double critAdd = 0, dodgeAdd = 0;
    std::string name;
    std::string borderRes;
    int width = 250;
    int height = 250;
};

class GlobalConfig {
public:
    static const std::vector<RewardItem>& getSignInRewards(int day);
    static const std::vector<TaskConfig>& getTaskConfigs();
    static const TaskConfig* getTaskConfig(int id);
    static std::string waveName(int wave);
    static float waveSpawnInterval(int wave);
    static float rule(const std::string& key);
    static double buffValue(int id, const std::string& key);
    static const AdditionConfig* getAdditionConfig(int id);
    static const std::vector<int>& getAllAdditionIds();
    // 加载配置文件
    static bool loadConfig(const std::string& path);
    static const TitleConfig* getTitleConfig(int id);
    static const std::vector<int>& getAllTitleIds();

    // 加载level-data关卡数据(levels数组下标即关卡id)
    static bool loadLevelData(const std::string& path);
    static const LevelData& getLevelData(int levelId);

    // 获取关卡数据总数(levels数组长度)
    static int getLevelDataCount();

    // 获取玩家配置
    static const UserConfig* getUserConfig(int level);

    // 获取玩家最高等级(User表最后一行；满级判定用)
    static int getMaxUserLevel();

    // 获取关卡奖励配置(Level表)
    static const LevelConfig* getLevelConfig(int level);

    // 获取家园配置
    static const HomeConfig* getHomeConfig(int level);

    // 获取建筑的金币产出配置；主宅与普通建筑共用此接口。
    static bool getBuildingOutputConfig(const std::string& name, int level, int& outputCd, int& outputMax);

    // 获取宅院/元素最高等级(配置表最后一行；满级判定用)
    static int getMaxHomeLevel();
    static int getMaxElementLevel(const std::string& name);

    // 按元素名获取家园元素配置(Farm/Bamboo/Kitchen/Willow/AppleTree/Walnut；
    // Home/营地等无元素配置的名称或等级<0返回nullptr)
    static const HomeElementConfig* getHomeElementConfig(const std::string& name, int level);

    // 获取家园元素配置
    static const HomeElementConfig* getKitchenConfig(int level);
    static const HomeElementConfig* getBambooConfig(int level);
    static const HomeElementConfig* getFarmConfig(int level);
    static const HomeElementConfig* getAppleTreeConfig(int level);
    static const HomeElementConfig* getWalnutConfig(int level);
    static const HomeElementConfig* getWillowConfig(int level);

    // 获取战斗配置
    static const CombatPlayerConfig* getCombatPlayerConfig(int id);
    static const WeaponConfig* getWeaponConfig(int id);
    static const MonsterConfig* getMonsterConfig(int id);
    static const std::vector<int>& getMonsterIds(bool bosses = false);
    static std::vector<int> getUnlockedMonsterIds(int level, bool bosses = false);
    static std::vector<int> getFifthWaveFlyingIds(int level);
    static std::vector<LevelDataMonster> rollWaveMonsters(const LevelDataWave& wave, std::mt19937& random,
        std::map<int,int>& groups, int baseHp, int level);
    static const SkillTableConfig* getSkillTableConfig(int id);
    static const BuffConfig* getBuffConfig(int id);

    // 获取全部Buff/技能表id(选择界面随机抽取用)
    static const std::vector<int>& getAllBuffIds();
    static const std::vector<int>& getAllSkillIds();

    // 获取全部角色id(角色界面翻页用,升序)
    static const std::vector<int>& getAllPlayerIds();
    // 获取全部武器id(武器弹窗列表用,升序)
    static const std::vector<int>& getAllWeaponIds();
    static const BaseRewardConfig* getBaseRewardConfig(int id);

private:
    static std::unordered_map<int, AdditionConfig> s_additions;
    // 配置数据（静态成员）
    static std::unordered_map<int, UserConfig> s_userConfigs;
    static std::unordered_map<int, LevelConfig> s_levelConfigs;
    static std::unordered_map<int, HomeConfig> s_homeConfigs;
    static std::unordered_map<int, HomeElementConfig> s_kitchenConfigs;
    static std::unordered_map<int, HomeElementConfig> s_bambooConfigs;
    static std::unordered_map<int, HomeElementConfig> s_farmConfigs;
    static std::unordered_map<int, HomeElementConfig> s_appleTreeConfigs;
    static std::unordered_map<int, HomeElementConfig> s_walnutConfigs;
    static std::unordered_map<int, HomeElementConfig> s_willowConfigs;
    static std::unordered_map<int, CombatPlayerConfig> s_combatPlayerConfigs;
    static std::unordered_map<int, WeaponConfig> s_weaponConfigs;
    static std::unordered_map<int, MonsterConfig> s_monsterConfigs;
    static std::unordered_map<int, SkillTableConfig> s_skillTableConfigs;
    static std::unordered_map<int, BuffConfig> s_buffConfigs;
    static std::vector<int> s_buffIds;  // 全部Buff id
    static std::vector<int> s_skillIds;  // 全部技能表id
    static std::vector<int> s_playerIds;  // 全部角色id
    static std::vector<int> s_weaponIds;  // 全部武器id
    static std::vector<LevelData> s_levelDatas; // 关卡数据列表(level-data.json)
};

#endif // GLOBAL_CONFIG_H
