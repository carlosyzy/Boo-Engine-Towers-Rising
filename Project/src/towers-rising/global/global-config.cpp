#include "global-config.h"
#include "boo.h"
#include "log.h"
#include "core/asset/json-asset.h"
#include <fstream>
#include <random>
#include <algorithm>
#include <numeric>

static std::vector<int> normalMonsterIds, bossMonsterIds;
const std::vector<int>& GlobalConfig::getMonsterIds(bool bosses) {
    return bosses ? bossMonsterIds : normalMonsterIds;
}

std::vector<int> GlobalConfig::getUnlockedMonsterIds(int level, bool bosses)
{
    if (level < 0) return {};
    const auto& all = getMonsterIds(bosses);
    const int interval = static_cast<int>(rule(bosses ? "boss_unlock_interval" : "monster_unlock_interval"));
    const size_t count = std::min(all.size(), static_cast<size_t>((bosses ? 1 : 2) + level / interval));
    return {all.begin(), all.begin() + count};
}

std::vector<int> GlobalConfig::getFifthWaveFlyingIds(int level)
{
    if (level < 0) return {};
    std::vector<int> flying;
    for (int id : getUnlockedMonsterIds(level))
        if (getMonsterConfig(id)->type == 2) flying.push_back(id);
    // 早期关卡也能在第5波补齐飞行怪，仅兜底最早一种，避免出现后期外观。
    if (flying.empty()) {
        for (int id : normalMonsterIds) if (getMonsterConfig(id)->type == 2) {
            flying.push_back(id);
            break;
        }
    }
    return flying;
}

std::vector<LevelDataMonster> GlobalConfig::rollWaveMonsters(const LevelDataWave& wave,
    std::mt19937& random, std::map<int,int>& groups, int baseHp, int level)
{
    const auto pool = getUnlockedMonsterIds(level);
    const auto bossPool = getUnlockedMonsterIds(level, true);
    if (wave.count < wave.bossCount + 6 || pool.size() < 2 ||
        (wave.bossCount > 0 && bossPool.empty())) return {};
    const int maxTypes = static_cast<int>(rule("max_monster_types"));
    if (groups.empty()) {
        auto ids = pool;
        std::shuffle(ids.begin(), ids.end(), random);
        groups[ids[0]] = 4;
        const bool firstFlying = getMonsterConfig(ids[0])->type == 2;
        const auto second = std::find_if(ids.begin()+1, ids.end(), [&](int id) {
            return !firstFlying || getMonsterConfig(id)->type != 2;
        });
        if (second == ids.end()) {groups.clear();return {};}
        groups[*second] = 2;
    }
    const int target = wave.count - wave.bossCount;
    int current = 0;
    for (const auto& [id,count] : groups) current += count;
    if (current > target) return {};
    const int added = target - current;
    std::vector<int> ids;
    for (const auto& [id,count] : groups) ids.push_back(id);
    std::vector<int> unused;
    const bool hasFlying = std::any_of(groups.begin(), groups.end(), [&](const auto& item) {
        return getMonsterConfig(item.first)->type == 2;
    });
    for (int id : pool)
        if (!groups.count(id) && (!hasFlying || getMonsterConfig(id)->type != 2)) unused.push_back(id);
    // 基础怪物每局最多四种，飞行种类最多一种；首领不占名额。
    int remaining = added;
    if (added >= 3 && static_cast<int>(groups.size()) < maxTypes) {
        // 第5波无飞行类型就直接补3只，不受普通开放池或30%概率限制。
        std::vector<int> flying;
        if (wave.number == 5 && !hasFlying) flying = getFifthWaveFlyingIds(level);
        const bool forceFlying = !flying.empty();
        if (forceFlying || (!unused.empty() && std::bernoulli_distribution(0.3)(random))) {
            const auto& candidates = forceFlying ? flying : unused;
            const int id = candidates[std::uniform_int_distribution<size_t>(0, candidates.size()-1)(random)];
            groups[id] = 3;
            remaining -= 3;
        }
    }
    for (int i=0; i<remaining; ++i)
        ++groups[ids[std::uniform_int_distribution<size_t>(0,ids.size()-1)(random)]];
    const int attack = std::max(1, baseHp / 10);
    std::vector<LevelDataMonster> result;
    for (const auto& [id,count] : groups)
        for (int i=0; i<count; ++i) result.push_back({id,wave.monsterHp,attack,false});
    // 首领从已开放池洗牌抽取，不占基础怪物的数量与种类上限。
    auto bosses = bossPool;
    std::shuffle(bosses.begin(), bosses.end(), random);
    for (int i=0; i<wave.bossCount; ++i)
        result.push_back({bosses[i % bosses.size()],
            wave.monsterHp * static_cast<int>(rule("boss_hp_weight")),
            attack * static_cast<int>(rule("boss_attack_weight")),true});
    return result;
}

// 固定战斗规则在代码维护；成长、装备、Buff、技能与加成继续读取 XLSX。
static const std::unordered_map<std::string, float> kBattleRules = {
    {"monster_unlock_interval", 3}, // 初始两种基础怪物，此后每三关开放一种
    {"boss_unlock_interval", 10}, // 初始一种首领，此后每十关开放一种
    {"max_monster_types", 4}, // 单局基础怪物类型上限，不含首领；飞行类型最多一种
    {"initial_attack", 5}, // 初始基础攻击（界面沿用战力名称）
    {"initial_hp", 60}, // 初始基础生命
    {"initial_move_speed", 180}, // 初始基础移速
    {"initial_attack_cd", 0.5f}, // 初始攻击冷却秒数
    {"initial_gold", 30}, // 初始金币
    {"initial_stamina", 30}, // 初始体力
    {"initial_dodge", 0.1f}, // 初始闪避概率
    {"initial_crit", 0.1f}, // 初始暴击概率
    {"min_attack_cd", 0.1f}, // 攻击冷却下限秒数；射速加成按基础CD线性缩短
    {"crit_multiplier", 2}, // 暴击伤害倍数
    {"skill_probability", 0.15f}, // 第3波起三选一包含未学习技能的概率
    {"weapon_buff_probability", 0.15f}, // 武器属性与首次选择不同时，每轮攻击触发武器属性
    {"heal_min", 0.8f}, // 恢复已损失生命的系数下限
    {"heal_max", 1}, // 恢复系数上限
    {"kills_per_drop", 10}, // 累计击杀每满此数量进行一次额外掉落判定
    {"drop_probability", 0.1f}, // 额外掉落概率；三个类别等概率
    {"drop_quantity", 5}, // 额外掉落数量
    {"wave_clear_delay", 2.5f}, // 波清后最短等待秒数
    {"pickup_delay", 1}, // 波清后开始统一吸取的秒数
    {"map_half_extent", 1000}, // 玩家与穿透箭使用的地图固定坐标半边长
    {"revive_delay", 8}, // 玩家复活所需战斗秒数
    {"opening_roll_duration", 2}, // 开局卷轴持续秒数
    {"entry_stamina_cost", 5}, // 每次挑战消耗体力（失败也消耗）
    {"boss_hp_weight", 6}, // 首领分配生命的相对权重
    {"melee_hp_weight", 3}, // 近战更耐打，权重不代表固定血量
    {"ranged_hp_weight", 2}, // 远程生命权重
    {"flying_hp_weight", 1}, // 飞行灵活、生命权重较低
    {"boss_attack_weight", 3}, // 首领分配攻击的相对权重
    {"spawn_radius", 80}, // 出生点周围散布半径
};
std::unordered_map<int,AdditionConfig> GlobalConfig::s_additions;
static std::vector<int> additionIds;
static const std::unordered_map<int, std::vector<RewardItem>> signinRewards = {
    {1, {{static_cast<int>(EBaseRewardId::Gold), 50}}},
    {2, {{static_cast<int>(EBaseRewardId::Stamina), 10}}},
    {3, {{static_cast<int>(EBaseRewardId::Gold), 100}}},
    {4, {{static_cast<int>(EBaseRewardId::Stamina), 15}}},
    {5, {{static_cast<int>(EBaseRewardId::Gold), 150}}},
    {6, {{static_cast<int>(EBaseRewardId::Stamina), 20}}},
    {7, {{static_cast<int>(EBaseRewardId::Stamina), 30}, {static_cast<int>(EBaseRewardId::RoleF_1003), 5}}},
};
static const std::vector<TaskConfig> taskConfigs = {
    {0, 0, "累积击杀怪物", {250, 500, 1000, 2000, 3000}, {{static_cast<int>(EBaseRewardId::Gold), 50}, {static_cast<int>(EBaseRewardId::Stamina), 10}, {static_cast<int>(EBaseRewardId::Exp), 10}}},
    {1, 1, "累积登陆天数", {1, 2, 3, 4, 5, 6, 7}, {{static_cast<int>(EBaseRewardId::Gold), 50}, {static_cast<int>(EBaseRewardId::Stamina), 10}, {static_cast<int>(EBaseRewardId::Exp), 10}}},
};
const std::vector<RewardItem>& GlobalConfig::getSignInRewards(int day) {
    static const std::vector<RewardItem> empty;
    auto it=signinRewards.find(day);return it==signinRewards.end()?empty:it->second;
}
const std::vector<TaskConfig>& GlobalConfig::getTaskConfigs() {return taskConfigs;}
const TaskConfig* GlobalConfig::getTaskConfig(int id) {
    for(const auto& c:taskConfigs) if(c.id==id)return &c;
    return nullptr;
}
const std::vector<int>& GlobalConfig::getAllAdditionIds() { return additionIds; }
float GlobalConfig::rule(const std::string& key) {
    const auto it=kBattleRules.find(key);
    if(it==kBattleRules.end()) { LOGE("[TowersRising:GlobalConfig]::Unknown battle rule: %s",key.c_str()); return 0; }
    return it->second;
}
double GlobalConfig::buffValue(int id,const std::string& key) {
    const auto* c=getBuffConfig(id);
    if(!c) return 0;
    const auto it=c->values.find(key);
    return it==c->values.end()?0:it->second;
}
const AdditionConfig* GlobalConfig::getAdditionConfig(int id) {
    auto it=s_additions.find(id);return it==s_additions.end()?nullptr:&it->second;
}
// 静态成员初始化
std::unordered_map<int, UserConfig> GlobalConfig::s_userConfigs;
std::unordered_map<int, LevelConfig> GlobalConfig::s_levelConfigs;
std::unordered_map<int, HomeConfig> GlobalConfig::s_homeConfigs;
std::unordered_map<int, HomeElementConfig> GlobalConfig::s_kitchenConfigs;
std::unordered_map<int, HomeElementConfig> GlobalConfig::s_bambooConfigs;
std::unordered_map<int, HomeElementConfig> GlobalConfig::s_farmConfigs;
std::unordered_map<int, HomeElementConfig> GlobalConfig::s_appleTreeConfigs;
std::unordered_map<int, HomeElementConfig> GlobalConfig::s_walnutConfigs;
std::unordered_map<int, HomeElementConfig> GlobalConfig::s_willowConfigs;
std::unordered_map<int, CombatPlayerConfig> GlobalConfig::s_combatPlayerConfigs;
std::unordered_map<int, WeaponConfig> GlobalConfig::s_weaponConfigs;
std::unordered_map<int, MonsterConfig> GlobalConfig::s_monsterConfigs;
std::unordered_map<int, SkillTableConfig> GlobalConfig::s_skillTableConfigs;
std::unordered_map<int, BuffConfig> GlobalConfig::s_buffConfigs;
std::vector<int> GlobalConfig::s_buffIds;
std::vector<int> GlobalConfig::s_skillIds;
std::vector<int> GlobalConfig::s_playerIds;
std::vector<int> GlobalConfig::s_weaponIds;
std::vector<LevelData> GlobalConfig::s_levelDatas;
// 未走配表的基础奖励：1金币、2体力、3经验；1002/1003为角色1002/1003的碎片(奖励id=角色id，
// 1000/1001默认解锁无碎片)
static const std::unordered_map<int, BaseRewardConfig> kBaseRewardConfigs = {
    {static_cast<int>(EBaseRewardId::Gold), {"金币", "images/icons/icons-atlas.atlas#icon-gold.png"}},
    {static_cast<int>(EBaseRewardId::Stamina), {"体力", "images/icons/icons-atlas.atlas#icon-stamina.png"}},
    {static_cast<int>(EBaseRewardId::Exp), {"经验", "images/icons/icons-atlas.atlas#icon-exp.png"}},
    {static_cast<int>(EBaseRewardId::CombatPower), {"战力", "images/icons/icons-atlas.atlas#icon-power.png"}},
    {static_cast<int>(EBaseRewardId::RoleF_1002), {"碎片", "images/icons/icons-atlas.atlas#frag-1002.png"}},
    {static_cast<int>(EBaseRewardId::RoleF_1003), {"碎片", "images/icons/icons-atlas.atlas#frag-1003.png"}},
    {static_cast<int>(EBaseRewardId::WeaponF), {"武器碎片", "images/icons/icons-atlas.atlas#frag-weapon.png"}},
};
static const std::unordered_map<int, std::pair<std::string, float>> waveSettings = {
    {1, {"初战", 1.0f}},
    {2, {"增援", 0.95f}},
    {3, {"侧翼", 0.9f}},
    {4, {"兽潮", 0.85f}},
    {5, {"强敌", 0.85f}},
    {6, {"远袭", 0.8f}},
    {7, {"突围", 0.8f}},
    {8, {"合围", 0.75f}},
    {9, {"重压", 0.75f}},
    {10, {"决战", 0.7f}},
};
std::string GlobalConfig::waveName(int wave) {
    auto it=waveSettings.find(wave);return it==waveSettings.end()?"":it->second.first;
}
float GlobalConfig::waveSpawnInterval(int wave) {
    auto it=waveSettings.find(wave);return it==waveSettings.end()?0:it->second.second;
}

// 空关卡数据(getLevelData在未加载或越界时返回)
static const LevelData kEmptyLevelData;
static std::unordered_map<int, TitleConfig> s_titleConfigs;
static std::vector<int> s_titleIds;

const TitleConfig* GlobalConfig::getTitleConfig(int id) {
    auto it = s_titleConfigs.find(id);
    return it == s_titleConfigs.end() ? nullptr : &it->second;
}
const std::vector<int>& GlobalConfig::getAllTitleIds() { return s_titleIds; }

// 解析msg字段（兼容数字与字符串，当前配置中msg暂为占位数字，后续会替换为文本）
static std::string _parseMsgJson(const json& value)
{
    if (!value.contains("msg")) return "";
    const json& msgJson = value["msg"];
    if (msgJson.is_string()) return msgJson.get<std::string>();
    if (msgJson.is_number_integer()) return std::to_string(msgJson.get<int>());
    return "";
}

// 资源路径规范化：配置表使用"image/"前缀，实际资源目录为"images/"
static std::string _normalizeResPath(const std::string& path)
{
    if (path.rfind("image/", 0) == 0) {
        return "images/" + path.substr(6);
    }
    return path;
}

// 解析资源路径字段(兼容数字占位：空单元格会转为数字0，此时视为空路径)
static std::string _parseResField(const json& value, const char* key)
{
    if (!value.contains(key)) return "";
    const json& field = value[key];
    if (field.is_string()) return _normalizeResPath(field.get<std::string>());
    return "";
}

bool GlobalConfig::loadConfig(const std::string& path) {
    LOGI("[TowersRising:GlobalConfig]::Loading: %s", path.c_str());
    
    Boo::Asset* asset = Boo::assetManager->loadAsset(path);
    Boo::JsonAsset* jsonAsset = dynamic_cast<Boo::JsonAsset*>(asset);
    if (!jsonAsset) {
        LOGE("[TowersRising:GlobalConfig]::Failed to load JSON: %s", path.c_str());
        return false;
    }
    
    json root = jsonAsset->getJson();
    if (root.is_null()) {
        LOGE("[TowersRising:GlobalConfig]::JSON is null");
        return false;
    }
    
    // 加成表仍由 XLSX 导出；固定规则、奖励、任务和签到在代码定义。
    if (!root.contains("Addition")) {
        LOGE("[TowersRising:GlobalConfig]::Config is stale: export game-config.xlsx first"); return false;
    }
    s_additions.clear(); additionIds.clear();
    s_userConfigs.clear();s_levelConfigs.clear();s_homeConfigs.clear();
    s_kitchenConfigs.clear();s_bambooConfigs.clear();s_farmConfigs.clear();
    s_appleTreeConfigs.clear();s_walnutConfigs.clear();s_willowConfigs.clear();
    s_monsterConfigs.clear();s_skillTableConfigs.clear();s_buffConfigs.clear();
    for (auto& [key,v]:root["Addition"].items())
        s_additions[std::stoi(key)]={v.at("name").get<std::string>(),_parseResField(v,"icon"),v.at("value").get<double>()};
    for(const auto& [id,config]:s_additions) additionIds.push_back(id);
    std::sort(additionIds.begin(),additionIds.end());
    // 加载 User 配置
    if (root.contains("User") && root["User"].is_object()) {
        json& userJson = root["User"];
        for (auto& [key, value] : userJson.items()) {
            int level = std::stoi(key);
            UserConfig config;
            config.exp = value.value("exp", 0);
            config.reward_power = value.value("reward_power", 0);
            config.reward_gold = value.value("reward_gold", 0);
            config.reward_stamina = value.value("reward_stamina", 0);
            s_userConfigs[level] = config;
        }
    }

    // 加载 Level 配置(关卡奖励)
    if (root.contains("Level") && root["Level"].is_object()) {
        json& levelJson = root["Level"];
        for (auto& [key, value] : levelJson.items()) {
            int level = std::stoi(key);
            LevelConfig config;
            config.rewardExp = value.value("reward_exp", 0);
            config.rewardPower = value.value("reward_power", 0);
            config.rewardGold = value.value("reward_gold", 0);
            config.recommendPower = value.value("recommend_power", 0);
            config.basePower = value.at("base_power").get<int>();
            s_levelConfigs[level] = config;
        }
    }

    // 加载 Home 配置
    if (root.contains("Home") && root["Home"].is_object()) {
        json& homeJson = root["Home"];
        for (auto& [key, value] : homeJson.items()) {
            int level = std::stoi(key);
            HomeConfig config;
            config.requirePlayerLevel = value.value("require_player_level", 0);
            config.upgradeGold = value.value("upgrade_gold", 0);
            config.rewardExp = value.value("reward_exp", 0);
            config.rewardPower = value.value("reward_power", 0);
            config.rewardGold = value.value("reward_gold", 0);
            config.rewardStamina = value.value("reward_stamina", 0);
            config.outputCd = value.value("output_cd", 0);
            config.outputMax = value.value("output_max", 0);
            config.msg = _parseMsgJson(value);
            s_homeConfigs[level] = config;
        }
    }
    
    // 加载 HomeKitchen 配置
    if (root.contains("HomeKitchen") && root["HomeKitchen"].is_object()) {
        json& elemJson = root["HomeKitchen"];
        for (auto& [key, value] : elemJson.items()) {
            int level = std::stoi(key);
            HomeElementConfig config;
            config.requireHomeLevel = value.value("require_home_level", level + 2);
            config.upgradeGold = value.value("upgrade_gold", 0);
            config.rewardExp = value.value("reward_exp", 0);
            config.rewardPower = value.value("reward_power", 0);
            config.outputCd = value.value("output_cd", 0);
            config.outputMax = value.value("output_max", 0);
            config.rewardStamina = value.value("reward_stamina", 0);
            config.msg = _parseMsgJson(value);
            s_kitchenConfigs[level] = config;
        }
    }
    
    // 加载 HomeBamboo 配置
    if (root.contains("HomeBamboo") && root["HomeBamboo"].is_object()) {
        json& elemJson = root["HomeBamboo"];
        for (auto& [key, value] : elemJson.items()) {
            int level = std::stoi(key);
            HomeElementConfig config;
            config.requireHomeLevel = value.value("require_home_level", level + 2);
            config.upgradeGold = value.value("upgrade_gold", 0);
            config.rewardExp = value.value("reward_exp", 0);
            config.rewardPower = value.value("reward_power", 0);
            config.outputCd = value.value("output_cd", 0);
            config.outputMax = value.value("output_max", 0);
            config.rewardStamina = value.value("reward_stamina", 0);
            config.msg = _parseMsgJson(value);
            s_bambooConfigs[level] = config;
        }
    }
    
    // 加载 HomeFarm 配置
    if (root.contains("HomeFarm") && root["HomeFarm"].is_object()) {
        json& elemJson = root["HomeFarm"];
        for (auto& [key, value] : elemJson.items()) {
            int level = std::stoi(key);
            HomeElementConfig config;
            config.requireHomeLevel = value.value("require_home_level", level + 2);
            config.upgradeGold = value.value("upgrade_gold", 0);
            config.rewardExp = value.value("reward_exp", 0);
            config.rewardPower = value.value("reward_power", 0);
            config.outputCd = value.value("output_cd", 0);
            config.outputMax = value.value("output_max", 0);
            config.rewardStamina = value.value("reward_stamina", 0);
            config.msg = _parseMsgJson(value);
            s_farmConfigs[level] = config;
        }
    }
    
    // 加载 HomeAppleTree 配置
    if (root.contains("HomeAppleTree") && root["HomeAppleTree"].is_object()) {
        json& elemJson = root["HomeAppleTree"];
        for (auto& [key, value] : elemJson.items()) {
            int level = std::stoi(key);
            HomeElementConfig config;
            config.requireHomeLevel = value.value("require_home_level", level + 2);
            config.upgradeGold = value.value("upgrade_gold", 0);
            config.rewardExp = value.value("reward_exp", 0);
            config.rewardPower = value.value("reward_power", 0);
            config.outputCd = value.value("output_cd", 0);
            config.outputMax = value.value("output_max", 0);
            config.rewardStamina = value.value("reward_stamina", 0);
            config.msg = _parseMsgJson(value);
            s_appleTreeConfigs[level] = config;
        }
    }
    
    // 加载 HomeWalnut 配置
    if (root.contains("HomeWalnut") && root["HomeWalnut"].is_object()) {
        json& elemJson = root["HomeWalnut"];
        for (auto& [key, value] : elemJson.items()) {
            int level = std::stoi(key);
            HomeElementConfig config;
            config.requireHomeLevel = value.value("require_home_level", level + 2);
            config.upgradeGold = value.value("upgrade_gold", 0);
            config.rewardExp = value.value("reward_exp", 0);
            config.rewardPower = value.value("reward_power", 0);
            config.outputCd = value.value("output_cd", 0);
            config.outputMax = value.value("output_max", 0);
            config.rewardStamina = value.value("reward_stamina", 0);
            config.msg = _parseMsgJson(value);
            s_walnutConfigs[level] = config;
        }
    }
    
    // 加载 HomeWillow 配置
    if (root.contains("HomeWillow") && root["HomeWillow"].is_object()) {
        json& elemJson = root["HomeWillow"];
        for (auto& [key, value] : elemJson.items()) {
            int level = std::stoi(key);
            HomeElementConfig config;
            config.requireHomeLevel = value.value("require_home_level", level + 2);
            config.upgradeGold = value.value("upgrade_gold", 0);
            config.rewardExp = value.value("reward_exp", 0);
            config.rewardPower = value.value("reward_power", 0);
            config.outputCd = value.value("output_cd", 0);
            config.outputMax = value.value("output_max", 0);
            config.rewardStamina = value.value("reward_stamina", 0);
            config.msg = _parseMsgJson(value);
            s_willowConfigs[level] = config;
        }
    }
    
    // 加载 Player 配置(战斗玩家)
    s_playerIds.clear();
    s_combatPlayerConfigs.clear();
    if (root.contains("Player") && root["Player"].is_object()) {
        json& playerJson = root["Player"];
        for (auto& [key, value] : playerJson.items()) {
            int id = std::stoi(key);
            CombatPlayerConfig config;
            config.defaultUnlocked = value.value("default_unlocked", 0) == 1;
            config.unlockFragment = value.value("unlock_fragment", 0);
            config.unlockGold = value.value("unlock_gold", 0);
            config.name = value.contains("name") && value["name"].is_string() ? value["name"].get<std::string>() : "";
            config.attackAdd = value.value("attack_add", 0.0);
            config.moveSpeedAdd = value.value("move_speed_add", 0.0);
            config.attackSpeedAdd = value.value("attack_speed_add", 0.0);
            config.hpAdd = value.value("hp_add", 0.0);
            config.dodgeAdd = value.value("dodge_add", 0.0);
            config.critAdd = value.value("crit_add", 0.0);
            config.frameIdleRes = _parseResField(value, "frame_idle_res");
            config.frameIdleNum = value.value("frame_idle_num", 0);
            config.frameIdleInterval = value.value("frame_idle_interval", 0.15f);
            config.frameWalkRes = _parseResField(value, "frame_walk_res");
            config.frameWalkNum = value.value("frame_walk_num", 0);
            config.frameWalkInterval = value.value("frame_walk_interval", 0.1f);
            config.width = value.value("width", 0.0f);
            config.height = value.value("height", 0.0f);
            config.icon = _parseResField(value, "icon");
            s_combatPlayerConfigs[id] = config;
            s_playerIds.push_back(id);
        }
        std::sort(s_playerIds.begin(), s_playerIds.end());
    }

    // 加载 Weapon 配置(武器)
    s_weaponIds.clear();
    s_weaponConfigs.clear();
    if (root.contains("Weapon") && root["Weapon"].is_object()) {
        json& weaponJson = root["Weapon"];
        for (auto& [key, value] : weaponJson.items()) {
            int id = std::stoi(key);
            WeaponConfig config;
            config.buffId = value.value("buff_id", 0);
            config.defaultUnlocked = value.value("default_unlocked", 0) == 1;
            config.unlockFragment = value.value("unlock_fragment", 0);
            config.unlockGold = value.value("unlock_gold", 0);
            config.anchorX = value.value("anchor_x", 0.5f);
            config.name = value.value("name", std::string());
            config.attackAdd = value.value("attack_add", 0.0);
            config.hpAdd = value.value("hp_add", 0.0);
            config.dodgeAdd = value.value("dodge_add", 0.0);
            config.critAdd = value.value("crit_add", 0.0);
            config.moveSpeedAdd = value.value("move_speed_add", 0.0);
            config.attackSpeedAdd = value.value("attack_speed_add", 0.0);
            config.attackRange = value.value("attack_range", 0.0f);
            config.frameIdleRes = _parseResField(value, "frame_idle_res");
            config.width = value.value("width", 0.0f);
            config.height = value.value("height", 0.0f);
            // 内嵌技能参数(原Skill表字段，随武器行配置)
            config.skill.moveSpeed = value.value("skill_move_speed", 0);
            config.skill.isFrame = value.value("skill_is_frame", 0);
            config.skill.frameRes = _parseResField(value, "skill_frame_res");
            config.skill.frameNum = value.value("skill_frame_num", 0);
            config.skill.frameInterval = value.value("skill_frame_interval", 0.1f);
            config.skill.width = value.value("skill_width", 0.0f);
            config.skill.height = value.value("skill_height", 0.0f);
            s_weaponConfigs[id] = config;
            s_weaponIds.push_back(id);
        }
        std::sort(s_weaponIds.begin(), s_weaponIds.end());
    }

    // 加载 Monster 配置(怪物)
    if (root.contains("Monster") && root["Monster"].is_object()) {
        json& monsterJson = root["Monster"];
        for (auto& [key, value] : monsterJson.items()) {
            int id = std::stoi(key);
            MonsterConfig config;
            config.skillRes = _parseResField(value, "skill_res");
            config.type = value.value("type", value.value("typ", 0));
            config.maxAttackDistance = value.value("max_attack_distance", config.type == 0 ? 0.0f : 500.0f);
            config.attackCd = value.value("attack_cd", config.type == 2 ? 1.2f : 0.8f);
            config.moveSpeed = value.value("move_speed", 0);
            config.isBoss = value.value("is_boss", 0) != 0;
            config.bodyWidth = value.at("body_width").get<float>();
            config.bodyHeight = value.at("body_height").get<float>();
            config.attackRange = value.value("attack_range", 0.0f);
            config.frameWalkRes = _parseResField(value, "frame_walk_res");
            config.frameWalkNum = value.value("frame_walk_num", 0);
            config.frameWalkInterval = value.value("frame_walk_interval", 0.08f);
            config.frameAttackRes = _parseResField(value, "frame_attack_res");
            config.frameAttackNum = value.value("frame_attack_num", 0);
            config.frameAttackInterval = value.value("frame_attack_interval", 0.1f);
            config.width = value.value("width", 0.0f);
            config.height = value.value("height", 0.0f);
            s_monsterConfigs[id] = config;
        }
    }
    normalMonsterIds.clear();bossMonsterIds.clear();
    for(const auto& [id,config]:s_monsterConfigs)
        (config.isBoss?bossMonsterIds:normalMonsterIds).push_back(id);
    std::sort(normalMonsterIds.begin(),normalMonsterIds.end());
    std::sort(bossMonsterIds.begin(),bossMonsterIds.end());

    // 加载 Skill 配置(技能表：分裂/加速等，第二波前供玩家选择)
    s_skillIds.clear();
    if (root.contains("Skill") && root["Skill"].is_object()) {
        json& skillJson = root["Skill"];
        for (auto& [key, value] : skillJson.items()) {
            int id = std::stoi(key);
            SkillTableConfig config;
            config.name = value.contains("name") && value["name"].is_string() ? value["name"].get<std::string>() : "";
            config.value0 = value.value("value0", 0.0f);
            config.value1 = value.value("value1", 0.0f);
            config.value2 = value.value("value2", 0.0f);
            config.msg = _parseMsgJson(value);
            config.icon = _parseResField(value, "icon");
            s_skillTableConfigs[id] = config;
            s_skillIds.push_back(id);
        }
    }

    // 加载 Buff 配置(Buff：灼烧/迟钝/雷电/暴击/索取/净化/灵动，参数按属性语义命名)
    s_buffIds.clear();
    if (root.contains("Buff") && root["Buff"].is_object()) {
        json& buffJson = root["Buff"];
        for (auto& [key, value] : buffJson.items()) {
            int id = std::stoi(key);
            BuffConfig config;
            config.name = value.contains("name") && value["name"].is_string() ? value["name"].get<std::string>() : "";
            config.msg = _parseMsgJson(value);
            config.icon = _parseResField(value, "icon");
            for (auto& [field,number]:value.items())
                if(number.is_number()) config.values[field]=number.get<double>();
            s_buffConfigs[id] = config;
            s_buffIds.push_back(id);
        }
    }

    LOGI("[TowersRising:GlobalConfig]::Config loaded successfully");
    s_titleConfigs.clear();
    s_titleIds.clear();
    if (root.contains("Title") && root["Title"].is_object()) {
        for (auto& [key, value] : root["Title"].items()) {
            int id = std::stoi(key);
            TitleConfig config;
            config.defaultUnlocked = value.value("default_unlocked", 0) == 1;
            config.attackAdd = value.value("attack_add", 0.0);
            config.hpAdd = value.value("hp_add", 0.0);
            config.moveSpeedAdd = value.value("move_speed_add", 0.0);
            config.attackSpeedAdd = value.value("attack_speed_add", 0.0);
            config.critAdd = value.value("crit_add", 0.0);
            config.dodgeAdd = value.value("dodge_add", 0.0);
            config.name = value.value("name", std::string());
            config.borderRes = _parseResField(value, "border_res");
            config.width = value.value("width", 250);
            config.height = value.value("height", 250);
            s_titleConfigs[id] = config;
            s_titleIds.push_back(id);
        }
        std::sort(s_titleIds.begin(), s_titleIds.end());
    }
    return true;
}

// 加载level-data关卡数据：顶层levels为数组，每项为一关完整数据(布局+波次+BOSS)
bool GlobalConfig::loadLevelData(const std::string& path) {
    LOGI("[TowersRising:GlobalConfig]::Loading: %s", path.c_str());

    s_levelDatas.clear();

    Boo::Asset* asset = Boo::assetManager->loadAsset(path);
    Boo::JsonAsset* jsonAsset = dynamic_cast<Boo::JsonAsset*>(asset);
    if (!jsonAsset) {
        LOGE("[TowersRising:GlobalConfig]::Failed to load JSON: %s", path.c_str());
        return false;
    }

    json root = jsonAsset->getJson();
    if (root.is_null() || !root.contains("levels") || !root["levels"].is_array()) {
        LOGE("[TowersRising:GlobalConfig]::Invalid JSON structure");
        return false;
    }

    for (auto& lvJson : root["levels"]) {
        LevelData data;
        data.level = lvJson.value("level", 0);
        data.map = lvJson.value("map", "");

        // 背景图与尺寸
        if (lvJson.contains("bg") && lvJson["bg"].is_object()) {
            const json& bg = lvJson["bg"];
            data.bgImg = bg.value("img", "");
            data.bgX = bg.value("x", 0.0f);
            data.bgY = bg.value("y", 0.0f);
            data.bgWidth = bg.value("width", 0.0f);
            data.bgHeight = bg.value("height", 0.0f);
        }

        // 建筑物位置与尺寸
        if (lvJson.contains("home") && lvJson["home"].is_object()) {
            const json& home = lvJson["home"];
            data.homeX = home.value("x", 0.0f);
            data.homeY = home.value("y", 0.0f);
            data.homeWidth = home.value("width", 0.0f);
            data.homeHeight = home.value("height", 0.0f);
        }

        // 玩家出生点
        if (lvJson.contains("player") && lvJson["player"].is_object()) {
            const json& player = lvJson["player"];
            data.playerX = player.value("x", 0.0f);
            data.playerY = player.value("y", 0.0f);
            data.playerWidth = player.value("width", 0.0f);
            data.playerHeight = player.value("height", 0.0f);
        }


        // 出生点列表
        if (lvJson.contains("nests") && lvJson["nests"].is_array()) {
            for (auto& nJson : lvJson["nests"]) {
                LevelDataNest nest;
                nest.nest = nJson.value("nest", "");
                nest.id = nJson.value("id", 0);
                nest.x = nJson.value("x", 0.0f);
                nest.y = nJson.value("y", 0.0f);
                data.nests.push_back(nest);
            }
        }

        const auto* config = getLevelConfig(data.level);
        if (!config || config->recommendPower <= 0 || data.level != static_cast<int>(s_levelDatas.size()) ||
            !lvJson.contains("waves") || lvJson.at("waves").size()!=10 || data.nests.empty()) {
            LOGE("[TowersRising:GlobalConfig]::Invalid level layout: %d",data.level);s_levelDatas.clear();return false;
        }
        for (size_t i=0; i<10; ++i) {
            const int bosses=lvJson.at("waves").at(i).value("bossCount",0);
            if (bosses<0 || (bosses>0 && bossMonsterIds.empty())) {
                s_levelDatas.clear();return false;
            }
            LevelDataWave wave;
            wave.number = static_cast<int>(i) + 1;
            wave.count = basicWaveCounts[i] + bosses;
            wave.monsterHp = config->recommendPower * 2;
            wave.bossCount = bosses;
            data.waves.push_back(wave);
        }

        s_levelDatas.push_back(data);
    }

    LOGI("[TowersRising:GlobalConfig]::Loaded %d levels", (int)s_levelDatas.size());
    return true;
}

// 按关卡id获取关卡数据：levels数组的下标即关卡id(0开始)，越界返回空数据
const LevelData& GlobalConfig::getLevelData(int levelId) {
    if (levelId < 0 || levelId >= (int)s_levelDatas.size()) {
        LOGW("[TowersRising:GlobalConfig]::levelId=%d out of range(%d)", levelId, (int)s_levelDatas.size());
        return kEmptyLevelData;
    }
    return s_levelDatas[levelId];
}

// 关卡数据总数(levels数组长度)
int GlobalConfig::getLevelDataCount() {
    return (int)s_levelDatas.size();
}

const UserConfig* GlobalConfig::getUserConfig(int level) {
    auto it = s_userConfigs.find(level);
    if (it != s_userConfigs.end()) {
        return &it->second;
    }
    return nullptr;
}

// 玩家最高等级(User表最后一行；等级>=该值即满级不可再升)
int GlobalConfig::getMaxUserLevel() {
    int maxLevel = 0;
    for (const auto& [level, config] : s_userConfigs) {
        if (level > maxLevel) maxLevel = level;
    }
    return maxLevel;
}

const LevelConfig* GlobalConfig::getLevelConfig(int level) {
	auto it = s_levelConfigs.find(level);
	if (it != s_levelConfigs.end()) {
		return &it->second;
	}
	return nullptr;
}

// 属性特效颜色(受击粒子/箭拖尾共用)：按属性id取色
void getAttrEffectColor(int attrId, float& r, float& g, float& b) {
	switch (attrId) {
	case kBuffIdBurn: r = 0xB9 / 255.0f; g = 0x5E / 255.0f; b = 0x4B / 255.0f; break; // 火：朱砂 #B95E4B
	case kBuffIdSlow: r = 0x98 / 255.0f; g = 0x73 / 255.0f; b = 0x4F / 255.0f; break; // 土：赭石 #98734F
	case kBuffIdLightning: r = 0x8C / 255.0f; g = 0x79 / 255.0f; b = 0xAC / 255.0f; break; // 雷：藕紫 #8C79AC
	case kBuffIdCrit: r = 0xC6 / 255.0f; g = 0xA4 / 255.0f; b = 0x5C / 255.0f; break; // 金：哑金 #C6A45C
	case kBuffIdLeech: r = 0x65 / 255.0f; g = 0x85 / 255.0f; b = 0x68 / 255.0f; break; // 木：松绿 #658568
	case kBuffIdPurify: r = 0x52 / 255.0f; g = 0x7C / 255.0f; b = 0x9A / 255.0f; break; // 水：靛青 #527C9A
	case kBuffIdWind: r = 0x8E / 255.0f; g = 0xBA / 255.0f; b = 0xB2 / 255.0f; break; // 风：淡青 #8EBAB2
	default:               r = 0.1f;  g = 0.1f;  b = 0.1f;  break; // 未绑定/未知：默认黑色
	}
}

const HomeConfig* GlobalConfig::getHomeConfig(int level) {
    auto it = s_homeConfigs.find(level);
    if (it != s_homeConfigs.end()) {
        return &it->second;
    }
    return nullptr;
}

bool GlobalConfig::getBuildingOutputConfig(const std::string& name, int level, int& outputCd, int& outputMax)
{
    outputCd = 0;
    outputMax = 0;
    if (name == "Home") {
        const HomeConfig* config = getHomeConfig(level);
        if (!config) return false;
        outputCd = config->outputCd;
        outputMax = config->outputMax;
        return true;
    }
    const HomeElementConfig* config = getHomeElementConfig(name, level);
    if (!config) return false;
    outputCd = config->outputCd;
    outputMax = config->outputMax;
    return true;
}

// 宅院最高等级(配置表最后一行；等级>=该值即满级不可再升)
int GlobalConfig::getMaxHomeLevel() {
    int maxLevel = 0;
    for (const auto& [level, config] : s_homeConfigs) {
        if (level > maxLevel) maxLevel = level;
    }
    return maxLevel;
}

// 元素最高等级(按名称取对应表；等级>=该值即满级不可再升)
int GlobalConfig::getMaxElementLevel(const std::string& name) {
    const std::unordered_map<int, HomeElementConfig>* configs = nullptr;
    if (name == "Kitchen") configs = &s_kitchenConfigs;
    else if (name == "Bamboo") configs = &s_bambooConfigs;
    else if (name == "Farm") configs = &s_farmConfigs;
    else if (name == "AppleTree") configs = &s_appleTreeConfigs;
    else if (name == "Walnut") configs = &s_walnutConfigs;
    else if (name == "Willow") configs = &s_willowConfigs;
    if (!configs) return 0;
    int maxLevel = 0;
    for (const auto& [level, config] : *configs) {
        if (level > maxLevel) maxLevel = level;
    }
    return maxLevel;
}

// 按元素名获取家园元素配置(等级<0或无对应表返回nullptr)
const HomeElementConfig* GlobalConfig::getHomeElementConfig(const std::string& name, int level) {
    if (level < 0) return nullptr;
    if (name == "Kitchen") return getKitchenConfig(level);
    if (name == "Bamboo") return getBambooConfig(level);
    if (name == "Farm") return getFarmConfig(level);
    if (name == "AppleTree") return getAppleTreeConfig(level);
    if (name == "Walnut") return getWalnutConfig(level);
    if (name == "Willow") return getWillowConfig(level);
    return nullptr;
}

const HomeElementConfig* GlobalConfig::getKitchenConfig(int level) {
    auto it = s_kitchenConfigs.find(level);
    if (it != s_kitchenConfigs.end()) {
        return &it->second;
    }
    return nullptr;
}

const HomeElementConfig* GlobalConfig::getBambooConfig(int level) {
    auto it = s_bambooConfigs.find(level);
    if (it != s_bambooConfigs.end()) {
        return &it->second;
    }
    return nullptr;
}

const HomeElementConfig* GlobalConfig::getFarmConfig(int level) {
    auto it = s_farmConfigs.find(level);
    if (it != s_farmConfigs.end()) {
        return &it->second;
    }
    return nullptr;
}

const HomeElementConfig* GlobalConfig::getAppleTreeConfig(int level) {
    auto it = s_appleTreeConfigs.find(level);
    if (it != s_appleTreeConfigs.end()) {
        return &it->second;
    }
    return nullptr;
}

const HomeElementConfig* GlobalConfig::getWalnutConfig(int level) {
    auto it = s_walnutConfigs.find(level);
    if (it != s_walnutConfigs.end()) {
        return &it->second;
    }
    return nullptr;
}

const HomeElementConfig* GlobalConfig::getWillowConfig(int level) {
    auto it = s_willowConfigs.find(level);
    if (it != s_willowConfigs.end()) {
        return &it->second;
    }
    return nullptr;
}

const CombatPlayerConfig* GlobalConfig::getCombatPlayerConfig(int id) {
    auto it = s_combatPlayerConfigs.find(id);
    if (it != s_combatPlayerConfigs.end()) {
        return &it->second;
    }
    return nullptr;
}

const WeaponConfig* GlobalConfig::getWeaponConfig(int id) {
    auto it = s_weaponConfigs.find(id);
    if (it != s_weaponConfigs.end()) {
        return &it->second;
    }
    return nullptr;
}

const std::vector<int>& GlobalConfig::getAllWeaponIds() { return s_weaponIds; }

const MonsterConfig* GlobalConfig::getMonsterConfig(int id) {
    auto it = s_monsterConfigs.find(id);
    if (it != s_monsterConfigs.end()) {
        return &it->second;
    }
    return nullptr;
}

const SkillTableConfig* GlobalConfig::getSkillTableConfig(int id) {
    auto it = s_skillTableConfigs.find(id);
    if (it != s_skillTableConfigs.end()) {
        return &it->second;
    }
    return nullptr;
}

const BuffConfig* GlobalConfig::getBuffConfig(int id) {
    auto it = s_buffConfigs.find(id);
    if (it != s_buffConfigs.end()) {
        return &it->second;
    }
    return nullptr;
}

const std::vector<int>& GlobalConfig::getAllBuffIds() {
    return s_buffIds;
}

const std::vector<int>& GlobalConfig::getAllSkillIds() {
    return s_skillIds;
}

const std::vector<int>& GlobalConfig::getAllPlayerIds() {
    return s_playerIds;
}

const BaseRewardConfig* GlobalConfig::getBaseRewardConfig(int id) {
    const auto it = kBaseRewardConfigs.find(id);
    if (it != kBaseRewardConfigs.end()) return &it->second;
    // 碎片奖励：奖励id即角色id(Player表)，映射为对应角色碎片
    // (名称=角色名+碎片，图标=frag-<roleId>.png，按需懒构建缓存)
    const CombatPlayerConfig* roleConfig = getCombatPlayerConfig(id);
    if (roleConfig) {
        static std::unordered_map<int, BaseRewardConfig> fragmentConfigs;
        auto [fragIt, inserted] = fragmentConfigs.try_emplace(id);
        if (inserted) {
            fragIt->second.name = roleConfig->name + "碎片";
            fragIt->second.icon = "images/icons/icons-atlas.atlas#frag-" + std::to_string(id) + ".png";
        }
        return &fragIt->second;
    }
    return nullptr;
}
