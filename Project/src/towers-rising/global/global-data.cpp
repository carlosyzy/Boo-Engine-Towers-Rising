#include "global-data.h"
#include "global-config.h"
#include "boo.h"
#include "log.h"
#include "core/util/local-util.h"
#include "core/util/time-util.h"
#include <charconv>
#include <cmath>
#include <algorithm>
#include <limits>


namespace {
    json profile = json::object();
    bool profileLoaded=false, profileDirty=false;
    int saveDepth=0;
    void loadProfile() {
        if(profileLoaded) return;
        profileLoaded=true;
        std::string raw;
        try { raw=Boo::LocalUtil::getString("player_profile_v1", ""); }
        catch (...) { return; } // 损坏的快照类型回退到旧键，由后续保存修复。
        if(!raw.empty() && json::accept(raw)) {
            auto parsed=json::parse(raw);
            if(parsed.is_object()) profile=std::move(parsed);
        }
    }
    void flushProfile() {
        if(!profileDirty || saveDepth) return;
        profile["version"]=1;
        Boo::LocalUtil::setString("player_profile_v1",profile.dump());
        profileDirty=false;
    }
    struct ProfileBatch {
        ProfileBatch(){loadProfile();++saveDepth;}
        ~ProfileBatch(){--saveDepth;flushProfile();}
    };
    template<class T> void saveValue(const std::string& key,const T& value) {
        loadProfile();profile[key]=value;profileDirty=true;flushProfile();
    }
    bool hasValue(const std::string& key) {loadProfile();return profile.contains(key)||Boo::LocalUtil::hasString(key);}
    int readInt(const std::string& key,int fallback=0) {
        loadProfile();return profile.contains(key)?profile.at(key).get<int>():Boo::LocalUtil::getInt(key,fallback);
    }
    bool readBool(const std::string& key,bool fallback=false) {
        loadProfile();return profile.contains(key)?profile.at(key).get<bool>():Boo::LocalUtil::getBool(key,fallback);
    }
    float readFloat(const std::string& key,float fallback=0) {
        loadProfile();return profile.contains(key)?profile.at(key).get<float>():Boo::LocalUtil::getFloat(key,fallback);
    }
    std::string readString(const std::string& key,const std::string& fallback="") {
        loadProfile();return profile.contains(key)?profile.at(key).get<std::string>():Boo::LocalUtil::getString(key,fallback);
    }
}

namespace
{
    constexpr int kDefaultPlayerLevel = 0;
    constexpr int kDefaultPlayerExp = 0;
    constexpr int kDefaultCombatPower = 5;
    constexpr int kDefaultPlayerHp = 60;
    constexpr int kDefaultMoveSpeed = 180;
    constexpr float kDefaultAttackCd = 0.5f;
    constexpr int kDefaultPlayerGold = 100;
    constexpr int kDefaultPlayerStamina = 20;
    constexpr int kDefaultBuildingLevel = 0;
    constexpr int kDefaultLockedBuildingLevel = -1;

    int loadPlayerInt(const std::string& key, int defaultValue)
    {
        try {
            return readInt(key, defaultValue);
        } catch (...) {
            saveValue(key, defaultValue);
            return defaultValue;
        }
    }
    float loadPlayerFloat(const std::string& key, float defaultValue)
    {
        try {
            return readFloat(key, defaultValue);
        } catch (...) {
            saveValue(key, defaultValue);
            return defaultValue;
        }
    }

}

/**
 * 玩家姓名
 */
std::string GlobalData::playerName = "Player";
int GlobalData::playerLevel = kDefaultPlayerLevel;
/**
 * 玩家等级
 */
int GlobalData::playerExp = kDefaultPlayerExp;
/**
 * 玩家战斗能力
 */
int GlobalData::combatPower = kDefaultCombatPower;
/**
 * 玩家生命值
 */
int GlobalData::playerHp = kDefaultPlayerHp;
/**
 * 玩家移动速度
 */
int GlobalData::moveSpeed = kDefaultMoveSpeed;
/**
 * 玩家攻击冷却时间
 */
float GlobalData::attackCd = kDefaultAttackCd;
/**
 * 玩家金币值
 */
int GlobalData::playerGold = kDefaultPlayerGold;
/**
 * 玩家体力值
 */
int GlobalData::playerStamina = kDefaultPlayerStamina;
float GlobalData::dodgeRate = 0.1f;   // 基础闪避概率，默认10%
float GlobalData::critRate = 0.1f;    // 基础暴击概率，默认10%
bool GlobalData::bgmOn = true;
bool GlobalData::sfxOn = true;

// 属性加成记录(基于基础值的比例；角色/武器进入对局时从配表赋值，game为局内临时加成，均无需持久化)
double GlobalData::roleAttackAdd = 0.0f;
double GlobalData::roleHpAdd = 0.0f;
double GlobalData::roleAttackSpeedAdd = 0.0f;
double GlobalData::roleMoveSpeedAdd = 0.0f;
double GlobalData::roleDodgeAdd = 0.0f;
double GlobalData::roleCritAdd = 0.0f;
double GlobalData::weaponAttackAdd = 0.0f;
double GlobalData::weaponHpAdd = 0.0f;
double GlobalData::weaponAttackSpeedAdd = 0.0f;
double GlobalData::weaponMoveSpeedAdd = 0.0f;
double GlobalData::weaponDodgeAdd = 0.0f;
double GlobalData::weaponCritAdd = 0.0f;
double GlobalData::titleAttackAdd = 0.0f;
double GlobalData::titleHpAdd = 0.0f;
double GlobalData::titleAttackSpeedAdd = 0.0f;
double GlobalData::titleMoveSpeedAdd = 0.0f;
double GlobalData::titleDodgeAdd = 0.0f;
double GlobalData::titleCritAdd = 0.0f;

// 签到
int GlobalData::signinDay = 1;         // 签到天数(1~7=当前可领取天,8=本轮已领完)
long long GlobalData::signinTime = 0;  // 最近签到时间(当天0点毫秒数)

// 任务
long long GlobalData::taskTime = 0;    // 任务刷新时间戳(最近刷新当天0点毫秒数)
int GlobalData::taskKillTier = 0;      // 已领取击杀任务档数，目标与总档数读取TaskConfig
int GlobalData::taskKillCount = 0;     // 今日累积击杀怪物数量(每日任务，新的一天重置)
long long GlobalData::totalMonsterKills = 0;
int GlobalData::taskLoginClaimed = 0;  // 登陆任务已领取天数(0~7，7=整条任务完成不再显示)
int GlobalData::taskLoginDays = 1;     // 累积登陆天数(默认1，每次检测到新的一天+1)

// 家园
int GlobalData::homeLevel = kDefaultBuildingLevel;

// 对局
int GlobalData::gameLevel = 0;
int GlobalData::playerRoleId = -1;    // 玩家角色id
int GlobalData::playerWeaponId = -1; // 玩家武器id

// 元素等级(默认解锁的元素为0级，未解锁的为-1)
int GlobalData::farmLevel = kDefaultBuildingLevel;
int GlobalData::bambooLevel = kDefaultBuildingLevel;
int GlobalData::kitchenLevel = kDefaultBuildingLevel;
int GlobalData::willowLevel = kDefaultBuildingLevel;
int GlobalData::appleTreeLevel = kDefaultBuildingLevel;
int GlobalData::walnutLevel = kDefaultBuildingLevel;
int GlobalData::warriorCampLevel = kDefaultLockedBuildingLevel;
int GlobalData::archerCampLevel = kDefaultLockedBuildingLevel;

void GlobalData::resetLocalCache()
{
	Boo::LocalUtil::clear();
    profile=json::object();profileLoaded=false;profileDirty=false;
}

namespace {
    int currentTitleId = -1;

    bool loadUnlocked(const std::string& key, bool defaultValue)
    {
        try { return readBool(key, defaultValue); }
        catch (...) { saveValue(key, defaultValue); return defaultValue; }
    }

    template<class Predicate>
    int firstUnlocked(const std::vector<int>& ids, Predicate unlocked)
    {
        int first = -1;
        for (int id : ids) {
            const bool active = unlocked(id); // 同时将每一项的默认状态写入本地。
            if (first < 0 && active) first = id;
        }
        return first;
    }

    // 一次性迁移旧ID。只在新键缺失时复制，保留已有的新ID存档。
    void migrateUnlockIds(const std::string& prefix, int oldFirst, int newFirst, int count)
    {
        for (int i = 0; i < count; ++i) {
            const auto oldKey = prefix + std::to_string(oldFirst + i);
            const auto newKey = prefix + std::to_string(newFirst + i);
            if (!hasValue(newKey) && hasValue(oldKey))
                saveValue(newKey, loadUnlocked(oldKey, false));
        }
    }

    void migrateSelection(const std::string& key, int oldFirst, int newFirst, int count)
    {
        if (!hasValue(key)) return;
        const int id = loadPlayerInt(key, -1);
        if (id >= oldFirst && id < oldFirst + count)
            saveValue(key, newFirst + id - oldFirst);
    }
}

bool GlobalData::isTitleUnlocked(int id)
{
    const auto* config = GlobalConfig::getTitleConfig(id);
    return config && loadUnlocked("titleUnlocked_" + std::to_string(id), config->defaultUnlocked);
}

bool GlobalData::isWeaponUnlocked(int id)
{
    const auto* config = GlobalConfig::getWeaponConfig(id);
    return config && loadUnlocked("weaponUnlocked_" + std::to_string(id), config->defaultUnlocked);
}

// 解锁武器(写本地缓存 weaponUnlocked_<id>)
void GlobalData::unlockWeapon(int id)
{
	if (!GlobalConfig::getWeaponConfig(id)) return;
	try { saveValue("weaponUnlocked_" + std::to_string(id), true); }
	catch (...) {}
}

void GlobalData::loadTitleData()
{
    if (loadPlayerInt("titleIdVersion", 0) < 1) {
        migrateUnlockIds("titleUnlocked_", 0, 100, 16);
        migrateSelection("titleId", 0, 100, 16);
        saveValue("titleIdVersion", 1);
    }
    const int fallback = firstUnlocked(GlobalConfig::getAllTitleIds(), isTitleUnlocked);
    currentTitleId = loadPlayerInt("titleId", fallback);
    if (!isTitleUnlocked(currentTitleId)) {
        currentTitleId = fallback;
        saveValue("titleId", currentTitleId);
    }
    refreshTitleBonus();
}

int GlobalData::getTitleId() { return currentTitleId; }

bool GlobalData::unlockTitle(int id)
{
	if (!GlobalConfig::getTitleConfig(id)) return false;
	if (!isTitleUnlocked(id)) saveValue("titleUnlocked_" + std::to_string(id), true);
	return true;
}

bool GlobalData::equipTitle(int id)
{
	if (!isTitleUnlocked(id)) return false;
	if (currentTitleId != id) {
		currentTitleId = id;
		saveValue("titleId", id);
	}
    refreshTitleBonus();
	return true;
}

void GlobalData::loadPlayerData()
{
	gameLevel = loadPlayerInt("gameLevel", 0);
	if (gameLevel < 0) setGameLevel(0);
	playerLevel = loadPlayerInt("playerLevel", kDefaultPlayerLevel);
	playerExp = loadPlayerInt("playerExp", kDefaultPlayerExp);
	combatPower = loadPlayerInt("combatPower", GlobalConfig::rule("initial_attack"));
	playerHp = loadPlayerInt("playerHp", GlobalConfig::rule("initial_hp"));
	moveSpeed = loadPlayerInt("moveSpeed", GlobalConfig::rule("initial_move_speed"));
	playerGold = loadPlayerInt("playerGold", GlobalConfig::rule("initial_gold"));
	playerStamina = loadPlayerInt("playerStamina", GlobalConfig::rule("initial_stamina"));
	attackCd = loadPlayerFloat("attackCd", GlobalConfig::rule("initial_attack_cd"));
	dodgeRate = loadPlayerFloat("dodgeRate", GlobalConfig::rule("initial_dodge"));
	critRate = loadPlayerFloat("critRate", GlobalConfig::rule("initial_crit"));
}

void GlobalData::setGameLevel(int value)
{
	if (value < 0) value = 0;
	if (gameLevel == value) return;
	gameLevel = value;
	saveValue("gameLevel", value);
}

void GlobalData::setPlayerLevel(int value)
{
	if (playerLevel == value) return;
	playerLevel = value;
	saveValue("playerLevel", value);
}

void GlobalData::setPlayerExp(int value)
{
	if (playerExp == value) return;
	playerExp = value;
	saveValue("playerExp", value);
}

void GlobalData::setCombatPower(int value)
{
	if (combatPower == value) return;
	combatPower = value;
	saveValue("combatPower", value);
}

void GlobalData::setPlayerHp(int value)
{
	if (playerHp == value) return;
	playerHp = value;
	saveValue("playerHp", value);
}

void GlobalData::setMoveSpeed(int value)
{
	if (moveSpeed == value) return;
	moveSpeed = value;
	saveValue("moveSpeed", value);
}

void GlobalData::setAttackCd(float value)
{
	if (attackCd == value || !std::isfinite(value)) return;
	attackCd = value;
	saveValue("attackCd", value);
}

void GlobalData::setPlayerGold(int value)
{
	if (playerGold == value) return;
	playerGold = value;
	saveValue("playerGold", value);
}

void GlobalData::setPlayerStamina(int value)
{
	if (playerStamina == value) return;
	playerStamina = value;
	saveValue("playerStamina", value);
}

void GlobalData::setDodgeRate(float value)
{
	if (dodgeRate == value || !std::isfinite(value)) return;
	dodgeRate = value;
	saveValue("dodgeRate", value);
}

void GlobalData::setCritRate(float value)
{
	if (critRate == value || !std::isfinite(value)) return;
	critRate = value;
	saveValue("critRate", value);
}

void GlobalData::setRoleBonus(double attackAdd, double hpAdd, double attackSpeedAdd, double moveSpeedAdd,
							  double dodgeAdd, double critAdd)
{
	roleAttackAdd = attackAdd;
	roleHpAdd = hpAdd;
	roleAttackSpeedAdd = attackSpeedAdd;
	roleMoveSpeedAdd = moveSpeedAdd;
	roleDodgeAdd = dodgeAdd;
	roleCritAdd = critAdd;
}

void GlobalData::setWeaponBonus(double attackAdd, double hpAdd, double attackSpeedAdd, double moveSpeedAdd,
								double dodgeAdd, double critAdd)
{
	weaponAttackAdd = attackAdd;
	weaponHpAdd = hpAdd;
	weaponAttackSpeedAdd = attackSpeedAdd;
	weaponMoveSpeedAdd = moveSpeedAdd;
	weaponDodgeAdd = dodgeAdd;
	weaponCritAdd = critAdd;
}

void GlobalData::setTitleBonus(double attackAdd, double hpAdd, double attackSpeedAdd, double moveSpeedAdd,
                               double dodgeAdd, double critAdd)
{
    titleAttackAdd = attackAdd;
    titleHpAdd = hpAdd;
    titleAttackSpeedAdd = attackSpeedAdd;
    titleMoveSpeedAdd = moveSpeedAdd;
    titleDodgeAdd = dodgeAdd;
    titleCritAdd = critAdd;
}

void GlobalData::refreshTitleBonus()
{
    const auto* title = GlobalConfig::getTitleConfig(getTitleId());
    if (!title || !isTitleUnlocked(getTitleId())) {
        setTitleBonus(0, 0, 0, 0, 0, 0);
        return;
    }
    setTitleBonus(title->attackAdd, title->hpAdd, title->attackSpeedAdd, title->moveSpeedAdd,
                  title->dodgeAdd, title->critAdd);
}

// 按当前使用角色/武器/称号从配表刷新加成记录(主界面显示加成值用)；
// 配置缺失时清零，避免沿用上一件装备的加成
void GlobalData::refreshBonusRecords()
{
    refreshTitleBonus();
    setRoleBonus(0,0,0,0);setWeaponBonus(0,0,0,0);
	const CombatPlayerConfig* roleConfig = GlobalConfig::getCombatPlayerConfig(playerRoleId);
	if (roleConfig) {
		setRoleBonus(roleConfig->attackAdd, roleConfig->hpAdd,
					 roleConfig->attackSpeedAdd, roleConfig->moveSpeedAdd,
					 roleConfig->dodgeAdd, roleConfig->critAdd);
	}
	const WeaponConfig* weaponConfig = GlobalConfig::getWeaponConfig(playerWeaponId);
	if (weaponConfig) {
		setWeaponBonus(weaponConfig->attackAdd, weaponConfig->hpAdd,
					   weaponConfig->attackSpeedAdd, weaponConfig->moveSpeedAdd,
					   weaponConfig->dodgeAdd, weaponConfig->critAdd);
	}
}

CombatStats GlobalData::calculateStats(const StatBonus& run, int buffId)
{
    CombatStats result;
    // double 汇总、最后一次取整，消除 float 表示误差导致的整数跳变。
    const auto rounded=[](double n){return static_cast<int>(std::ceil(n-1e-6));};
    const double baseCrit = buffId == kBuffIdCrit ? GlobalConfig::buffValue(kBuffIdCrit, "crit_chance") : critRate;
    auto& bonus = result.bonus;
    bonus.attack = roleAttackAdd + weaponAttackAdd + titleAttackAdd + run.attack;
    bonus.hp = roleHpAdd + weaponHpAdd + titleHpAdd + run.hp;
    bonus.moveSpeed = roleMoveSpeedAdd + weaponMoveSpeedAdd + titleMoveSpeedAdd + run.moveSpeed;
    bonus.attackSpeed = roleAttackSpeedAdd + weaponAttackSpeedAdd + titleAttackSpeedAdd + run.attackSpeed;
    bonus.dodge = roleDodgeAdd + weaponDodgeAdd + titleDodgeAdd + run.dodge;
    bonus.crit = (baseCrit - critRate) + roleCritAdd + weaponCritAdd + titleCritAdd + run.crit;
    bonus.attackRange = run.attackRange;

    result.attack = rounded(combatPower * (1.0 + bonus.attack));
    result.maxHp = rounded(playerHp * (1.0 + bonus.hp));
    result.moveSpeed = rounded(moveSpeed * (1.0 + bonus.moveSpeed));
    result.attackCd = std::max(GlobalConfig::rule("min_attack_cd"), static_cast<float>(attackCd * (1.0 - bonus.attackSpeed)));
    result.dodge = std::clamp(static_cast<float>(dodgeRate + bonus.dodge), 0.0f, 1.0f);
    result.crit = std::clamp(static_cast<float>(critRate + bonus.crit), 0.0f, 1.0f);
    return result;
}
int GlobalData::getFinalCombatPower(){return calculateStats().attack;}
int GlobalData::getFinalPlayerHp(){return calculateStats().maxHp;}
int GlobalData::getFinalMoveSpeed(){return calculateStats().moveSpeed;}
float GlobalData::getFinalAttackCd(){return calculateStats().attackCd;}
float GlobalData::getFinalDodge(){return calculateStats().dodge;}
float GlobalData::getFinalCrit(){return calculateStats().crit;}

void GlobalData::loadAudioSettings()
{
	try {
		bgmOn = readBool("bgmOn", true);
	} catch (...) {
		bgmOn = true;
		saveValue("bgmOn", bgmOn);
	}
	try {
		sfxOn = readBool("sfxOn", true);
	} catch (...) {
		sfxOn = true;
		saveValue("sfxOn", sfxOn);
	}
}

void GlobalData::setBgmOn(bool value)
{
	if (bgmOn == value) return;
	bgmOn = value;
	saveValue("bgmOn", value);
}

void GlobalData::setSfxOn(bool value)
{
	if (sfxOn == value) return;
	sfxOn = value;
	saveValue("sfxOn", value);
}

void GlobalData::loadBuildingData()
{
	const char* names[] = {"Home", "Farm", "Bamboo", "Kitchen", "Willow", "AppleTree", "Walnut", "WarriorCamp", "ArcherCamp"};
	for (const std::string name : names) {
		const int defaultLevel = name == "WarriorCamp" || name == "ArcherCamp"
			? kDefaultLockedBuildingLevel : kDefaultBuildingLevel;
		*elementLevelValue(name) = loadPlayerInt("building_" + name + "_level", defaultLevel);
	}
}

int* GlobalData::elementLevelValue(const std::string& name)
{
	if (name == "Home") return &homeLevel;
	if (name == "Farm") return &farmLevel;
	if (name == "Bamboo") return &bambooLevel;
	if (name == "Kitchen") return &kitchenLevel;
	if (name == "Willow") return &willowLevel;
	if (name == "AppleTree") return &appleTreeLevel;
	if (name == "Walnut") return &walnutLevel;
	if (name == "WarriorCamp") return &warriorCampLevel;
	if (name == "ArcherCamp") return &archerCampLevel;
	return nullptr;
}

int GlobalData::getElementLevel(const std::string& name)
{
	const int* value = elementLevelValue(name);
	return value ? *value : -1;
}

void GlobalData::setElementLevel(const std::string& name, int level)
{
	int* value = elementLevelValue(name);
	if (!value || *value == level) return;
	*value = level;
	saveValue("building_" + name + "_level", level);
}

// =========================================================================
// 建筑金币产出：时间戳持久化 + 可领数计算 + 领取
// =========================================================================

// 各产出元素的累积起始时间戳(毫秒)
std::unordered_map<std::string, long long> GlobalData::s_outputTimes;

// 产出元素累积起始时间戳缓存key(output_time_Farm ...)，long long按字符串存取
std::string GlobalData::outputTimeLocalKey(const std::string& name)
{
	return "output_time_" + name;
}

// 全部产出型建筑名（主宅、厨房、农田、竹林和三种树）
const std::vector<std::string>& GlobalData::getOutputElementNames()
{
	static const std::vector<std::string> kNames = {"Home", "Kitchen", "Farm", "Bamboo", "Willow", "AppleTree", "Walnut"};
	return kNames;
}

// 从本地缓存读取各产出元素的累积起始时间戳(游戏打开时调用一次)：
// 缓存缺失/非法时使用当前时刻并立即持久化，确保未领取就退出也能累计离线产出。
void GlobalData::loadOutputData()
{
	s_outputTimes.clear();
	const long long now = Boo::TimeUtil::nowTime();
	for (const std::string& name : getOutputElementNames()) {
		const std::string key = outputTimeLocalKey(name);
		long long time = now;
		try {
			const std::string timeStr = readString(key, std::to_string(now));
			size_t parsed = 0;
			time = std::stoll(timeStr, &parsed);
			if (parsed != timeStr.size() || time <= 0 || time > now) {
				time = now;
				saveValue(key, std::to_string(time));
			}
		} catch (...) {
			time = now;
			saveValue(key, std::to_string(time));
		}
		s_outputTimes[name] = time;
	}
	LOGI("[TowersRising:GlobalData]::load output data for %d elements", int(s_outputTimes.size()));
}

// 当前可领取的产出金币数：floor(经过秒数/每枚所需秒数)并封顶(未解锁/无配置返回0)
int GlobalData::getOutputCoin(const std::string& name)
{
	const auto it = s_outputTimes.find(name);
	if (it == s_outputTimes.end()) return 0;
	int outputCd = 0;
	int outputMax = 0;
	if (!GlobalConfig::getBuildingOutputConfig(name, getElementLevel(name), outputCd, outputMax)
		|| outputCd <= 0 || outputMax <= 0) return 0;
	long long elapsedMs = Boo::TimeUtil::nowTime() - it->second;
	if (elapsedMs < 0) elapsedMs = 0;
	long long coin = elapsedMs / (outputCd * 1000LL);
	if (coin > outputMax) coin = outputMax;
	return (int)coin;
}

// 领取产出金币：时间戳重置为当前时刻并写回缓存(从0重新累积)
int GlobalData::claimOutputCoin(const std::string& name)
{
	const int coin = getOutputCoin(name);
	if (coin <= 0) return 0;
	const long long now = Boo::TimeUtil::nowTime();
	s_outputTimes[name] = now;
	saveValue(outputTimeLocalKey(name), std::to_string(now));
	LOGI("[TowersRising:GlobalData]::claim output coin [%s] +%d", name.c_str(), coin);
	return coin;
}

// =========================================================================
// 签到：本地缓存读写与跨天判断
// =========================================================================

// 1天毫秒数
static const long long kSigninDayMs = 24LL * 60 * 60 * 1000;

// 当天0点毫秒数(本地时区：年月日时分秒毫秒全0)
long long GlobalData::getTodayZeroMs()
{
	return Boo::TimeUtil::getMillisecond(
		Boo::TimeUtil::getYear(), Boo::TimeUtil::getMonth(), Boo::TimeUtil::getDay());
}

// 从本地缓存读取签到数据(游戏打开时调用一次)：
// 天数默认1；时间默认昨天0点(首次启动当天0点-昨天0点=1天,当天即视为可签到)
void GlobalData::loadSignInData()
{
	signinDay = readInt("signinDay", 1);
	if (signinDay < 1) signinDay = 1;
	if (signinDay > 8) signinDay = 8;

	long long defaultTime = getTodayZeroMs() - kSigninDayMs; // 昨天零点
	signinTime = defaultTime;
	if (hasValue("signinTime")) {
		std::string timeStr = readString("signinTime", "");
		if (!timeStr.empty()) {
			// 缓存中时间戳按字符串存取，转回long long；非法数据回退默认值
			try {
				signinTime = std::stoll(timeStr);
			} catch (...) {
				signinTime = defaultTime;
			}
		}
	}
	if (signinTime <= 0) signinTime = defaultTime;
	LOGI("[TowersRising:GlobalData]::load signin day=%d time=%lld", signinDay, signinTime);
}

// 签到数据写回本地缓存(天数int/时间long long按字符串存)
void GlobalData::saveSignInData()
{
    ProfileBatch batch;
	saveValue("signinDay", signinDay);
	saveValue("signinTime", std::to_string(signinTime));
}

// 今天是否可签到：当前时间-上次领取天零点>24小时(过了一天即可领)
bool GlobalData::isSigninClaimable()
{
	return Boo::TimeUtil::nowTime() - signinTime > kSigninDayMs;
}

// =========================================================================
// 任务：本地缓存读写与跨天检测
// =========================================================================

// 从本地缓存读取任务数据(游戏启动load场景调用，即"每次登陆"检测一次)：
// 击杀档次/击杀数默认0，登陆已领取默认0，累积登陆天数默认1；
// 新的一天(当天0点-上次刷新时间>=1天)：
// 每日击杀任务重置默认值，累积登陆天数+1，更新时间戳，最后统一写回缓存
void GlobalData::loadTaskData()
{
    ProfileBatch batch;
	taskKillTier = loadPlayerInt("taskKillTier", 0);
	if (taskKillTier < 0) taskKillTier = 0;
	taskKillCount = loadPlayerInt("taskKillCount", 0);
	if (taskKillCount < 0) taskKillCount = 0;
    // Migrate the known daily count once; lifetime history before this feature is unavailable.
    totalMonsterKills = taskKillCount;
    if (hasValue("totalMonsterKills")) {
        try {
            const auto text = readString("totalMonsterKills", "");
            size_t end = 0;
            const long long value = std::stoll(text, &end);
            if (end == text.size() && value >= 0) totalMonsterKills = value;
        } catch (...) {}
    }
    saveValue("totalMonsterKills", std::to_string(totalMonsterKills));
	taskLoginClaimed = loadPlayerInt("taskLoginClaimed", 0);
	if (taskLoginClaimed < 0) taskLoginClaimed = 0;
	taskLoginDays = loadPlayerInt("taskLoginDays", 1);
	if (taskLoginDays < 1) taskLoginDays = 1;

	// 时间戳默认当天0点(首次启动不算新的一天，累积登陆天数保持默认1)
	long long defaultTime = getTodayZeroMs();
	taskTime = defaultTime;
	if (hasValue("taskTime")) {
		std::string timeStr = readString("taskTime", "");
		if (!timeStr.empty()) {
			// 缓存中时间戳按字符串存取，转回long long；非法数据回退默认值
			try {
				taskTime = std::stoll(timeStr);
			} catch (...) {
				taskTime = defaultTime;
			}
		}
	}
	if (taskTime <= 0) taskTime = defaultTime;

	// 新的一天：每日击杀任务重置默认值，累积登陆天数+1，更新时间戳
	if (getTodayZeroMs() - taskTime >= kSigninDayMs) {
		taskKillTier = 0;
		taskKillCount = 0;
		taskLoginDays += 1;
		taskTime = getTodayZeroMs();
		LOGI("[TowersRising:GlobalData]::task new day, reset kill data, login days=%d", taskLoginDays);
	}
	saveTaskData();
	LOGI("[TowersRising:GlobalData]::load task tier=%d kills=%d loginClaimed=%d loginDays=%d",
		 taskKillTier, taskKillCount, taskLoginClaimed, taskLoginDays);
}

// 任务数据写回本地缓存(时间long long按字符串存)
void GlobalData::saveTaskData()
{
    ProfileBatch batch;
	saveValue("taskKillTier", taskKillTier);
	saveValue("taskKillCount", taskKillCount);
	saveValue("taskLoginClaimed", taskLoginClaimed);
	saveValue("taskLoginDays", taskLoginDays);
	saveValue("taskTime", std::to_string(taskTime));
}

// 累积击杀怪物数量+1并写回本地缓存(战斗中怪物死亡时调用)
void GlobalData::addTaskKill()
{
    ProfileBatch batch;
	if (taskKillCount < std::numeric_limits<int>::max()) taskKillCount += 1;
	saveValue("taskKillCount", taskKillCount);
    if (totalMonsterKills < std::numeric_limits<long long>::max()) ++totalMonsterKills;
    saveValue("totalMonsterKills", std::to_string(totalMonsterKills));
}

int GlobalData::getWeaponFragments()
{
    return std::max(0, loadPlayerInt("weapon_frag", 0));
}

int GlobalData::addWeaponFragments(int delta)
{
    const int value = static_cast<int>(std::clamp<long long>(
        static_cast<long long>(getWeaponFragments()) + delta, 0, std::numeric_limits<int>::max()));
    saveValue("weapon_frag", value);
    return value;
}

bool GlobalData::grantReward(const RewardItem& reward)
{
    if (reward.num <= 0) return false;
    const auto add=[](int current,int delta){return static_cast<int>(std::clamp<long long>(
        static_cast<long long>(current)+delta,0,std::numeric_limits<int>::max()));};
    switch (static_cast<EBaseRewardId>(reward.id)) {
    case EBaseRewardId::Gold: setPlayerGold(add(getPlayerGold(),reward.num)); return true;
    case EBaseRewardId::Stamina: setPlayerStamina(add(getPlayerStamina(),reward.num)); return true;
    case EBaseRewardId::Exp: setPlayerExp(add(getPlayerExp(),reward.num)); return true;
    case EBaseRewardId::CombatPower: setCombatPower(add(getCombatPower(),reward.num)); return true;
    case EBaseRewardId::WeaponF: addWeaponFragments(reward.num); return true;
    default:
        if (!GlobalConfig::getCombatPlayerConfig(reward.id)) return false;
        addRoleFragment(reward.id, reward.num);
        return true;
    }
}

// =========================================================================
// 角色：解锁状态本地缓存 + 当前使用角色持久化
// =========================================================================

// 角色解锁状态缓存key(role_100 / role_101 ...)，int：1解锁/0未解锁
std::string GlobalData::roleLocalKey(int roleId)
{
	return "role_" + std::to_string(roleId);
}

// 默认激活状态来自Player表，缓存中的0和1均优先于配表默认值。
void GlobalData::initRoleData()
{
    if (loadPlayerInt("roleIdVersion", 0) < 1) {
        for (int oldId = 100; oldId <= 103; ++oldId) {
            const int id = oldId + 900;
            if (!hasValue(roleLocalKey(id)) && hasValue(roleLocalKey(oldId)))
                saveValue(roleLocalKey(id), loadPlayerInt(roleLocalKey(oldId), 0));
            if (!hasValue(roleFragmentLocalKey(id)) && hasValue(roleFragmentLocalKey(oldId)))
                saveValue(roleFragmentLocalKey(id), loadPlayerInt(roleFragmentLocalKey(oldId), 0));
        }
        migrateSelection("role_use", 100, 1000, 4);
        saveValue("roleIdVersion", 1);
    }
    const auto& ids = GlobalConfig::getAllPlayerIds();
    const int fallback = firstUnlocked(ids, isRoleUnlocked);
    for (int id : ids) getRoleFragment(id);
    playerRoleId = loadPlayerInt("role_use", fallback);
    if (!isRoleUnlocked(playerRoleId)) {
        playerRoleId = fallback;
        saveValue("role_use", playerRoleId);
    }
}

bool GlobalData::isRoleUnlocked(int roleId)
{
    const auto* config = GlobalConfig::getCombatPlayerConfig(roleId);
    return config && loadPlayerInt(roleLocalKey(roleId), config->defaultUnlocked ? 1 : 0) == 1;
}

void GlobalData::unlockRole(int roleId)
{
    if (GlobalConfig::getCombatPlayerConfig(roleId)) saveValue(roleLocalKey(roleId), 1);
}

void GlobalData::saveRoleUse(int roleId)
{
    if (!isRoleUnlocked(roleId)) return;
    playerRoleId = roleId;
    saveValue("role_use", roleId);
    refreshBonusRecords();
}

void GlobalData::initWeaponData()
{
    if (loadPlayerInt("weaponIdVersion", 0) < 1) {
        migrateUnlockIds("weaponUnlocked_", 1000, 10000, 11);
        migrateSelection("weapon_use", 1000, 10000, 11);
        saveValue("weaponIdVersion", 1);
    }
    const int fallback = firstUnlocked(GlobalConfig::getAllWeaponIds(), isWeaponUnlocked);
    playerWeaponId = loadPlayerInt("weapon_use", fallback);
    if (!isWeaponUnlocked(playerWeaponId)) {
        playerWeaponId = fallback;
        saveValue("weapon_use", playerWeaponId);
    }
}

void GlobalData::saveWeaponUse(int weaponId)
{
    if (!isWeaponUnlocked(weaponId)) return;
    playerWeaponId = weaponId;
    saveValue("weapon_use", weaponId);
    refreshBonusRecords();
}

// =========================================================================
// 角色碎片：本地缓存读写
// =========================================================================

// 角色碎片数量缓存key(role_frag_100 / role_frag_101 ...)，int：碎片数量
std::string GlobalData::roleFragmentLocalKey(int roleId)
{
	return "role_frag_" + std::to_string(roleId);
}

// 读取角色碎片数量(读 role_frag_<id> 缓存，默认0)
int GlobalData::getRoleFragment(int roleId)
{
	return readInt(roleFragmentLocalKey(roleId), 0);
}

// 增减角色碎片数量并写回缓存(delta可为负，下限0)
int GlobalData::addRoleFragment(int roleId, int delta)
{
	int value = static_cast<int>(std::clamp<long long>(static_cast<long long>(readInt(roleFragmentLocalKey(roleId), 0))+delta,0,std::numeric_limits<int>::max()));
	if (value < 0) value = 0;
	saveValue(roleFragmentLocalKey(roleId), value);
	return value;
}

std::vector<RewardItem> GlobalData::grantRewards(const std::vector<RewardItem>& rewards) {
    ProfileBatch batch;
    std::vector<RewardItem> granted;
    for(const auto& reward:rewards) if(grantReward(reward)) granted.push_back(reward);
    return granted;
}

int GlobalData::getBattleExpReward(int level) {
    const auto* stage = GlobalConfig::getLevelConfig(level);
    const auto* user = GlobalConfig::getUserConfig(playerLevel);
    if (!stage) return 0;
    // 通关经验最多一个当前等级门槛；保留已有经验，任务/建筑奖励仍可正常连续升级。
    return std::max(0, user && user->exp > 0 ? std::min(stage->rewardExp, user->exp) : stage->rewardExp);
}

bool GlobalData::settleBattle(const std::string& battleId, int level, bool win, int& unlockedTitleId) {
    unlockedTitleId = 0;
    if(battleId.empty() || readString("last_battle_settled", "")==battleId) return false;
    ProfileBatch batch;
    if(win) {
        const auto* c=GlobalConfig::getLevelConfig(level);
        if(!c) return false;
        grantRewards({{static_cast<int>(EBaseRewardId::Exp),getBattleExpReward(level)},
                      {static_cast<int>(EBaseRewardId::Gold),c->rewardGold},
                      {static_cast<int>(EBaseRewardId::CombatPower),c->rewardPower}});
        if ((level + 1) % 3 == 0) {
            const auto& titles = GlobalConfig::getAllTitleIds();
            const auto next = std::find_if(titles.begin(), titles.end(), [](int id) {
                return !GlobalData::isTitleUnlocked(id);
            });
            static std::mt19937 random(std::random_device{}());
            if (next != titles.end() && std::bernoulli_distribution(0.15)(random) &&
                unlockTitle(*next) && equipTitle(*next)) {
                unlockedTitleId = *next;
            }
        }
        if(level+1<GlobalConfig::getLevelDataCount()) setGameLevel(std::max(gameLevel,level+1));
    }
    saveValue("last_battle_settled",battleId);
    return true;
}

bool GlobalData::tryUnlockWeapon(int id) {
    const auto* c=GlobalConfig::getWeaponConfig(id);
    if(!c || isWeaponUnlocked(id)) return false;
    if(c->unlockFragment<0 || c->unlockGold<0 || getWeaponFragments()<c->unlockFragment || playerGold<c->unlockGold) return false;
    ProfileBatch batch;
    addWeaponFragments(-c->unlockFragment);
    setPlayerGold(playerGold-c->unlockGold);
    unlockWeapon(id);
    return true;
}

std::vector<UserUpgrade> GlobalData::collectLevelUps() {
    ProfileBatch batch;
    std::vector<UserUpgrade> levels;
    while(playerLevel<GlobalConfig::getMaxUserLevel()) {
        const auto* c=GlobalConfig::getUserConfig(playerLevel);
        if(!c || c->exp<=0 || playerExp<c->exp) break;
        const int before=combatPower;
        setPlayerExp(playerExp-c->exp);setPlayerLevel(playerLevel+1);
        setCombatPower(combatPower+c->reward_power);
        grantRewards({{static_cast<int>(EBaseRewardId::Gold),c->reward_gold},
                      {static_cast<int>(EBaseRewardId::Stamina),c->reward_stamina}});
        levels.push_back({playerLevel,before,combatPower,c->reward_gold});
    }
    return levels;
}

bool GlobalData::tryUnlockRole(int id) {
    const auto* c=GlobalConfig::getCombatPlayerConfig(id);
    if(!c || isRoleUnlocked(id) || c->unlockFragment<0 || c->unlockGold<0 ||
       getRoleFragment(id)<c->unlockFragment || playerGold<c->unlockGold) return false;
    ProfileBatch batch;
    addRoleFragment(id,-c->unlockFragment);setPlayerGold(playerGold-c->unlockGold);unlockRole(id);
    return true;
}

bool GlobalData::canUpgradeElement(const std::string& name) {
    const int level=getElementLevel(name),home=getElementLevel("Home");
    if(level<0) return false;
    if(name!="Home") {
        const auto* c=GlobalConfig::getHomeElementConfig(name,level);
        return c && level<GlobalConfig::getMaxElementLevel(name)
            && home+1>=c->requireHomeLevel;
    }
    const auto* c=GlobalConfig::getHomeConfig(level);
    // 宅院只受玩家等级和金币约束，不再要求其他建筑追平。
    if(!c || level>=GlobalConfig::getMaxHomeLevel() || playerLevel+1<c->requirePlayerLevel) return false;
    return true;
}

ElementUpgrade GlobalData::tryUpgradeElement(const std::string& name,int fromLevel) {
    ElementUpgrade result;
    if(getElementLevel(name)!=fromLevel || !canUpgradeElement(name)) return result;
    int cost=0,exp=0,power=0,gold=0,stamina=0;
    if(name=="Home") {
        const auto* c=GlobalConfig::getHomeConfig(fromLevel);
        cost=c->upgradeGold;exp=c->rewardExp;power=c->rewardPower;gold=c->rewardGold;stamina=c->rewardStamina;
    } else {
        const auto* c=GlobalConfig::getHomeElementConfig(name,fromLevel);
        if(!c) return result;
        cost=c->upgradeGold;exp=c->rewardExp;power=c->rewardPower;stamina=c->rewardStamina;
    }
    if(cost<0 || playerGold<cost) return result;
    ProfileBatch batch;
    result.powerBefore=combatPower;
    setPlayerGold(playerGold-cost);setCombatPower(combatPower+power);
    result.rewards=grantRewards({{static_cast<int>(EBaseRewardId::Gold),gold},
        {static_cast<int>(EBaseRewardId::Exp),exp},{static_cast<int>(EBaseRewardId::Stamina),stamina}});
    setElementLevel(name,fromLevel+1);
    result.powerAfter=combatPower;result.applied=true;
    return result;
}

std::vector<RewardItem> GlobalData::claimSignIn(int day) {
    if(day!=signinDay || !isSigninClaimable()) return {};
    const auto& configured=GlobalConfig::getSignInRewards(day);
    if(configured.empty()) return {};
    ProfileBatch batch;
    signinDay=day+1;signinTime=getTodayZeroMs();saveSignInData();
    return grantRewards(configured);
}

std::vector<RewardItem> GlobalData::claimTask(int taskId) {
    const auto* c=GlobalConfig::getTaskConfig(taskId);
    if(!c || (c->type!=0 && c->type!=1)) return {};
    int& tier=c->type==0?taskKillTier:taskLoginClaimed;
    const int progress=c->type==0?taskKillCount:taskLoginDays;
    if(tier<0 || tier>=static_cast<int>(c->targets.size()) || progress<c->targets[tier]) return {};
    ProfileBatch batch;
    ++tier;saveTaskData();return grantRewards(c->rewards);
}
