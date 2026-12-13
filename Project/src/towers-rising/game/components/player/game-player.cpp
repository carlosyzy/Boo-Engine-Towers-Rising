#include "../../../core/sprite-resource.h"
#include "game-player.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "../../../core/components/ui-frame-animation.h"
#include "../../../global/global-config.h"
#include "../../../global/global-data.h"
#include "../buff/game-buff-slow.h"
#include "../monster/game-monster.h"
#include "../game-map.h"
#include "../game-mgr.h"
#include "../ui/game-ui-life-bar.h"
#include "game-player-skill.h"
#include "../../game-entity.h"
#include <cmath>
#include <algorithm>
#include <random>

// 移动边界
static float mapHalf() {return GlobalConfig::rule("map_half_extent");}
// 玩家纵向移动边界：按非全面屏高度1280设计(半高640)，避免非全面屏时跑出屏幕。
// (地图移动偏移按全面屏1600计算，但玩家自身边界仍按1280)
static const float kPlayerViewHalfH = 800.0f; // 1280/2

// 动画帧间隔(秒)
static const float kIdleInterval = 0.15f;    // 站立
static const float kWalkInterval = 0.1f;     // 行走

// 玩家死亡后复活倒计时(秒)：期间可移动，不可攻击也不可被攻击
static float reviveDelay() {return GlobalConfig::rule("revive_delay");}

GamePlayer::GamePlayer(std::string name, Boo::Node* node, std::string uuid)
	: GameActor(name, node, uuid)
	, _m_playerNode(nullptr)
	, _m_weaponNode(nullptr)
	, _m_weaponSprite(nullptr)
	, _m_frameAnim(nullptr)
	, _m_rangeNode(nullptr)
	, _m_rangeVisible(false)
	, _m_idleInterval(kIdleInterval)
	, _m_walkInterval(kWalkInterval)
	, _m_dirX(0.0f)
	, _m_dirY(0.0f)
	, _m_moving(false)
	, _m_controlEnabled(false)
	, _m_animWalk(false)
	, _m_faceX(1.0f)
	, _m_faceY(0.0f)
	, _m_posX(0.0f)
	, _m_posY(0.0f)
	, _m_maxX(mapHalf())
	, _m_maxY(kPlayerViewHalfH)
	, _m_roleId(-1)
	, _m_weaponId(-1)
	, _m_skillConfig(nullptr)
	, _m_attackRange(0.0f)
	, _m_attackCd(0.0f)
	, _m_attackCdTimer(0.0f)
	, _m_attackTarget(nullptr)
	, _m_deadTimer(0.0f)
{
	_m_baseType = EObjectType::Player;
	_m_displayName = "Player";
}

GamePlayer::~GamePlayer() {}

void GamePlayer::OnAwake()
{
	GameEntity::gamePlayer = this;

	GameActor::OnAwake(); // 初始化 _m_node
	this->_m_posX = this->_m_node->getPosition().getX();
	this->_m_posY = this->_m_node->getPosition().getY();

	// 创建玩家节点与武器节点(根节点本身无UISprite，为纯控制节点)
	// 帧动画与尺寸等由 initRole/initWeapon 按配置初始化
	_createChildren();
}

// 创建两个子节点：玩家(Sprite + 帧动画) 与 武器(Weapon，弓)
void GamePlayer::_createChildren()
{
	if (!_m_node) return;

	// 玩家节点：绑定UISprite与帧动画组件(尺寸由initRole按配置设置)
	_m_playerNode = new Boo::Node2D("Sprite");
	_m_playerNode->setPosition(0.0f, 0.0f, 0.0f);
	_m_playerNode->setAnchor(0.5f, 0.5f);
	_m_node->addChild(_m_playerNode);
	Boo::UISprite* playerSprite = dynamic_cast<Boo::UISprite*>(_m_playerNode->addComponent("UISprite"));
	if (playerSprite) {
		// playerSprite->setMaterial("shader/ui.mtl");
	}

	_m_frameAnim = dynamic_cast<UIFrameAnimation*>(_m_playerNode->addComponent("BattleFrameAnimation"));

	// 武器节点：绑定UISprite，显示武器贴图(贴图与尺寸由initWeapon按配置设置)
	_m_weaponNode = new Boo::Node2D("Weapon");
	_m_weaponNode->setPosition(0.0f, 0.0f, 0.0f);
	_m_weaponNode->setAnchor(0.5f, 0.5f);
	_m_node->addChild(_m_weaponNode);
	_m_weaponSprite = dynamic_cast<Boo::UISprite*>(_m_weaponNode->addComponent("UISprite"));

	// 攻击范围显示节点(默认隐藏，尺寸由initWeapon按攻击范围设置)
	_createRangeNode();
}

// 攻击范围显示节点：位于玩家显示层之下(z略小)，默认隐藏。
// 贴图 images/game/game-atlas.atlas#player-attack-range.png，Custom模式，直径=攻击范围*2
void GamePlayer::_createRangeNode()
{
	if (!_m_node) return;

	_m_rangeNode = new Boo::Node2D("AttackRange");
	_m_rangeNode->setPosition(0.0f, 0.0f, -0.1f);
	_m_rangeNode->setAnchor(0.5f, 0.5f);
	_m_node->addChild(_m_rangeNode);
	_m_rangeNode->setActive(false);
	_m_rangeVisible = false;

	Boo::UISprite* sprite = dynamic_cast<Boo::UISprite*>(_m_rangeNode->addComponent("UISprite"));
	if (sprite) {
		sprite->setSizeMode(Boo::ESizeMode::Custom);
		// sprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(sprite, "images/game/game-atlas.atlas#player-attack-range.png");
		sprite->setAlpha(0.5);
	}
}

// 攻击范围显示：1.5倍攻击范围内存在存活怪物时显示，否则隐藏
void GamePlayer::_updateRangeVisible()
{
	if (!_m_rangeNode || _m_attackRange <= 0.0f) return;

	float range = _m_attackRange * 1.5f;
	float rangeSq = range * range;
	bool enemyNear = false;
	for (GameMonster* monster : GameEntity::gameMonsters) {
		if (!monster || !monster->isAlive()) continue;
		Boo::Node2D* n = monster->getNode2D();
		if (!n) continue;
		float dx = n->getPosition().getX() - _m_posX;
		float dy = n->getPosition().getY() - _m_posY;
		if (dx * dx + dy * dy <= rangeSq) {
			enemyNear = true;
			break;
		}
	}

	// 仅状态变化时切换，避免每帧setActive
	if (enemyNear != _m_rangeVisible) {
		_m_rangeVisible = enemyNear;
		_m_rangeNode->setActive(enemyNear);
	}
}

void GamePlayer::OnEnable() {}

void GamePlayer::Update(float deltaTime)
{
	if (!GameMgr::applyBattleTime(deltaTime)) return;
	// 未受控(资源加载/过场动画期间)：跳过移动与地图居中，避免覆盖过场动画
	if (!_m_controlEnabled || !GameEntity::canMovePlayer()) return;

	// 死亡倒计时：到时复活(死亡期间仍可移动，不可攻击也不可被攻击)
	if (_m_dead && GameEntity::canSimulateCombat()) {
		_m_deadTimer += deltaTime;
		if (_m_deadTimer >= reviveDelay()) {
			_revive();
		}
	}

	// 仅刷新玩家移动与居中，状态由 setMoveState 传入(定身时不可移动)
	const auto* activeMap = GameEntity::gameMap;
	if (_m_moving && !isFrozen() && !(activeMap && activeMap->isJudgmentActive())) {
		_m_posX += _m_dirX * (float)_m_moveSpeed * deltaTime;
		_m_posY += _m_dirY * (float)_m_moveSpeed * deltaTime;

		// 边界钳制
		if (_m_posX < -_m_maxX) _m_posX = -_m_maxX;
		if (_m_posX > _m_maxX)  _m_posX = _m_maxX;
		if (_m_posY < -_m_maxY) _m_posY = -_m_maxY;
		if (_m_posY > _m_maxY)  _m_posY = _m_maxY;
	}

	// 更新玩家节点位置(本地坐标，相对地图；z按y动态层级)
	if (_m_node) {
		_m_node->setPosition(_m_posX, _m_posY, _m_posY * 0.001f);
	}

	// 地图反向移动，使玩家始终保持在屏幕中心
	GameMap* map = GameEntity::gameMap;
	if (map) {
		map->setOffset(-_m_posX, -_m_posY);
	}

	// 移动时更新玩家朝向(归一化)，无目标时武器/翻转使用
	if (_m_moving && (_m_dirX != 0.0f || _m_dirY != 0.0f)) {
		float len = std::sqrt(_m_dirX * _m_dirX + _m_dirY * _m_dirY);
		if (len > 0.0001f) {
			_m_faceX = _m_dirX / len;
			_m_faceY = _m_dirY / len;
		}
	}

	// 波清和死亡期间仍可移动，角色与武器跟随摇杆。
	if (!GameEntity::canSimulateCombat() || _m_dead) {
		_m_attackTarget = nullptr;
		if (_m_playerNode) {
			_m_playerNode->setScale(_m_faceX < 0.0f ? -1.0f : 1.0f, 1.0f, 1.0f);
		}
		_updateWeaponTransform(_m_faceX, _m_faceY);
		return;
	}

	// 攻击范围显示：1.5倍范围内有怪物时显示
	_updateRangeVisible();

	// 每帧检测最近的怪物作为攻击目标，更新玩家朝向、武器，并处理攻击范围与CD
	_updateAttackTarget(deltaTime);
}

void GamePlayer::LateUpdate(float deltaTime) {}

void GamePlayer::OnDisable() {}

void GamePlayer::OnDestroy()
{
	if (GameEntity::gamePlayer == this) {
		GameEntity::gamePlayer = nullptr;
	}
}

// 死亡：进入8秒死亡状态——角色/弓半透明、血条与攻击范围隐藏、
// 清空攻击目标(不可攻击；isAlive为false怪物不再锁定玩家，beAttack直接返回)，
// 仍可操作移动；倒计时由Update累计，到reviveDelay()触发_revive复活
void GamePlayer::_onDeath()
{
	LOGI("[TowersRising:GamePlayer]::_onDeath - dead, revive after %.1fs", reviveDelay());
	_m_deadTimer = 0.0f;
	_m_attackTarget = nullptr;

	// 角色与弓半透明
	Boo::UISprite* playerSprite = dynamic_cast<Boo::UISprite*>(
		_m_playerNode ? _m_playerNode->getComponent("UISprite") : nullptr);
	if (playerSprite) {
		playerSprite->setAlpha(0.5f);
	}
	if (_m_weaponSprite) {
		_m_weaponSprite->setAlpha(0.5f);
	}

	// 攻击范围与血条隐藏
	if (_m_rangeNode) {
		_m_rangeNode->setActive(false);
	}
	_m_rangeVisible = false;
	if (_m_lifeBar) {
		_m_lifeBar->setBarVisible(false);
	}
}

// 复活：恢复角色/弓不透明、血条显示并满血，可重新攻击与被攻击
void GamePlayer::_revive()
{
	LOGI("[TowersRising:GamePlayer]::_revive");
	_m_dead = false;
	_m_deadTimer = 0.0f;
	_m_hp = _m_maxHp;

	// 恢复角色与弓不透明
	Boo::UISprite* playerSprite = dynamic_cast<Boo::UISprite*>(
		_m_playerNode ? _m_playerNode->getComponent("UISprite") : nullptr);
	if (playerSprite) {
		playerSprite->setAlpha(1.0f);
	}
	if (_m_weaponSprite) {
		_m_weaponSprite->setAlpha(1.0f);
	}

	// 血条恢复显示并刷新为满血
	if (_m_lifeBar) {
		_m_lifeBar->setBarVisible(true);
		_m_lifeBar->setHp(_m_hp, _m_maxHp);
	}
}

// 初始化角色：按角色id读取玩家配置，初始化数值属性(初始=当前)与待机/行走动画
void GamePlayer::initRole(int roleId, GameUILifeBar* lifeBar)
{
	const CombatPlayerConfig* config = GlobalConfig::getCombatPlayerConfig(roleId);
	if (!config) {
		LOGE("[TowersRising:GamePlayer]::initRole - Player config not found (id=%d)", roleId);
		return;
	}
	_m_roleId = roleId;

	// 生命条：top节点下玩家绿色进度条(首次受击显示)
	setLifeBar(lifeBar);

	// 数值属性(基础值)：攻击力 = 当前战力；血量为全局生命值；移速为全局值(均走GameData，不走配表)
	initStats(GlobalData::getCombatPower(), GlobalData::getPlayerHp(), GlobalData::getMoveSpeed());

    _m_runBonus={};_m_doubleEnabled=false;_m_pierceEnabled=false;_m_splitEnabled=false;
    GlobalData::setRoleBonus(config->attackAdd,config->hpAdd,config->attackSpeedAdd,config->moveSpeedAdd,config->dodgeAdd,config->critAdd);
    GlobalData::refreshTitleBonus();
	// 节点尺寸(根节点与显示子节点一致)
	if (_m_node && config->width > 0 && config->height > 0) {
		_m_node->setSize(config->width, config->height);
	}
	if (_m_playerNode && config->width > 0 && config->height > 0) {
		_m_playerNode->setSize(config->width, config->height);
	}

	// 本局图集已预载；帧数组只保存图集帧名，散图配置仍保存加载路径。
	_m_usesAtlas = config->frameIdleRes.find('#') != std::string::npos;
	_m_animationAtlas = _m_usesAtlas ? SpriteResource::atlas(config->frameIdleRes) : nullptr;
	_buildFrameList(config->frameIdleRes, config->frameIdleNum, _m_idleFrames);
	_buildFrameList(config->frameWalkRes, config->frameWalkNum, _m_walkFrames);
	_m_idleInterval = config->frameIdleInterval > 0.0f ? config->frameIdleInterval : kIdleInterval;
	_m_walkInterval = config->frameWalkInterval > 0.0f ? config->frameWalkInterval : kWalkInterval;

	// 重新加载动画：若当前在移动则切回行走，否则站立
	_m_animWalk = false;
	if (_m_frameAnim && !_m_moving && !_m_idleFrames.empty()) {
		_playAnimation(_m_idleInterval, _m_idleFrames);
	}
}

// 初始化武器：按武器id读取武器配置，配置攻击参数并施加属性加成
void GamePlayer::initWeapon(int weaponId)
{
	const WeaponConfig* config = GlobalConfig::getWeaponConfig(weaponId);
	if (!config) {
		LOGE("[TowersRising:GamePlayer]::initWeapon - Weapon config not found (id=%d)", weaponId);
		return;
	}
	_m_weaponId = weaponId;
	if (_m_weaponNode) _m_weaponNode->setAnchor(config->anchorX, 0.5f);

	// 攻击参数(来自武器配置)：技能参数取内嵌skill字段
	_m_skillConfig = &config->skill;
	_m_baseAttackRange = config->attackRange;

	// Weapon表加成值赋值到全局加成记录(战力/血量/攻速/移速)，后续统一从记录读取
	GlobalData::setWeaponBonus(config->attackAdd, config->hpAdd, config->attackSpeedAdd, config->moveSpeedAdd,
							  config->dodgeAdd, config->critAdd);

    _m_attackCd=GlobalData::calculateStats(_m_runBonus,getBuffId()).attackCd;
	_m_attackCdTimer = 0.0f;
	_m_attackTarget = nullptr;

    _refreshStats();
    _m_hp=_m_maxHp;
    if(_m_lifeBar) _m_lifeBar->setHp(_m_hp,_m_maxHp);

	// 武器贴图与尺寸
	if (_m_weaponSprite && !config->frameIdleRes.empty()) {
		// _m_weaponSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(_m_weaponSprite, config->frameIdleRes);
	}
	if (_m_weaponNode && config->width > 0 && config->height > 0) {
		_m_weaponNode->setSize(config->width, config->height);
	}
}

// 施加局内Buff被动加成(选择Buff后由GameMgr调用，比例基于基础值立即作用)：
// 攻击/生命/移速走applyBonus(当前 += 初始*比例，生命同时提升上限与当前值)；
// 攻速为反向属性(缩短CD)：攻击CD -= 基础CD * 攻速加成比例
void GamePlayer::applyInGameBonus(double attackRatio,double hpRatio,double moveSpeedRatio,double attackSpeedRatio)
{
    _m_runBonus.attack+=attackRatio;_m_runBonus.hp+=hpRatio;
    _m_runBonus.moveSpeed+=moveSpeedRatio;_m_runBonus.attackSpeed+=attackSpeedRatio;
    _refreshStats();
}

void GamePlayer::_refreshStats() {
    _m_attackRange = static_cast<float>(_m_baseAttackRange * (1.0 + _m_runBonus.attackRange));
    if (_m_rangeNode && _m_attackRange > 0) {
        const float diameter = _m_attackRange * 2.0f - 30.0f;
        _m_rangeNode->setSize(diameter, diameter);
    }
    const int oldMax=_m_maxHp;
    _m_stats=GlobalData::calculateStats(_m_runBonus,getBuffId());
    _m_attack=_m_stats.attack;_m_moveSpeed=_m_stats.moveSpeed;_m_attackCd=_m_stats.attackCd;
    _m_maxHp=_m_stats.maxHp;
    if(!_m_dead) _m_hp=std::clamp(_m_hp+_m_maxHp-oldMax,0,_m_maxHp);
    _m_attackCdTimer=std::min(_m_attackCdTimer,_m_attackCd);
    if(_m_lifeBar) _m_lifeBar->setHp(_m_hp,_m_maxHp);
}


void GamePlayer::activateBuff(int buffId)
{
    setBuffId(buffId);
    _m_windShots = 0;
    _m_attackWeaponBuff = 0;
    _refreshStats();
}

void GamePlayer::_buildFrameList(const std::string& base, int count, std::vector<std::string>& out)
{
	out.clear();
	for (int i = 0; i < count; i++) {
		out.push_back(SpriteResource::frameName(SpriteResource::frame(base, i)));
	}
}

// 每帧更新玩家朝向/武器与攻击逻辑。
// 显示模式：优先朝向攻击范围内的锁定目标；否则朝向1.5倍范围内最近怪物；
//          否则保持玩家朝向(摇杆拖动方向)。
// 目标锁定策略(实际攻击用)：选中目标后不再每帧取最近，仅两种情况重新选择：
// 1. 目标死亡(状态位)；2. 目标超出攻击范围。
void GamePlayer::_updateAttackTarget(float deltaTime)
{
	if (!_m_playerNode) return;

	GameMonster* target = _m_attackTarget;
	Boo::Node2D* monNode = nullptr;

	// 已锁定目标：通过怪物死亡状态位校验(怪物死亡后延迟销毁，窗口内状态可安全读取)
	bool needRetarget = true;
	if (target && target->isAlive()) {
		monNode = target->getNode2D();
		if (monNode) {
			float dx = monNode->getPosition().getX() - _m_posX;
			float dy = monNode->getPosition().getY() - _m_posY;
			float dist = std::sqrt(dx * dx + dy * dy);
			if (dist <= _m_attackRange) {
				needRetarget = false; // 目标存活且在攻击范围内：保持锁定
			}
		}
	}
	if (needRetarget) {
		_m_attackTarget = nullptr; // 目标死亡或超出范围：解除锁定
		target = nullptr;
		monNode = nullptr;
	}

	// 未锁定/需重新选择：选择距离玩家最近的怪物
	if (needRetarget) {
		float nearestDistSq = -1.0f;
		for (GameMonster* monster : GameEntity::gameMonsters) {
			if (!monster || !monster->isAlive()) continue;
			Boo::Node2D* n = dynamic_cast<Boo::Node2D*>(monster->getNode());
			if (!n) continue;

			float mx = n->getPosition().getX();
			float my = n->getPosition().getY();
			float dx = _m_posX - mx;
			float dy = _m_posY - my;
			float distSq = dx * dx + dy * dy;
			if (nearestDistSq < 0.0f || distSq < nearestDistSq) {
				nearestDistSq = distSq;
				target = monster;
				monNode = n;
			}
		}
	}

	// 弓和箭共享锁定目标；没有攻击范围内目标时才瞄准附近最近的怪物。
	Boo::Node2D* aimNode = nullptr;
	if (target && monNode && target->isAlive()) {
		const float dx = monNode->getPosition().getX() - _m_posX;
		const float dy = monNode->getPosition().getY() - _m_posY;
		if (dx * dx + dy * dy <= _m_attackRange * _m_attackRange) aimNode = monNode;
	}
	if (!aimNode) {
		const float detectRange = _m_attackRange * 1.5f;
		const float detectSq = detectRange * detectRange;
		float aimDistSq = -1.0f;
		for (GameMonster* monster : GameEntity::gameMonsters) {
			if (!monster || !monster->isAlive()) continue;
			Boo::Node2D* n = monster->getNode2D();
			if (!n) continue;
			const float dx = n->getPosition().getX() - _m_posX;
			const float dy = n->getPosition().getY() - _m_posY;
			const float distSq = dx * dx + dy * dy;
			if (distSq <= detectSq && (aimDistSq < 0.0f || distSq < aimDistSq)) {
				aimDistSq = distSq;
				aimNode = n;
			}
		}
	}

	if (aimNode) {
		// 瞄准模式：玩家在怪物右侧 -> 面朝左(x缩放-1)；左侧 -> 面朝右(x缩放1)
		float aimX = aimNode->getPosition().getX();
		float aimY = aimNode->getPosition().getY();
		if (_m_playerNode) {
			_m_playerNode->setScale(_m_posX > aimX ? -1.0f : 1.0f, 1.0f, 1.0f);
		}
		_updateWeaponTransform(aimX - _m_posX, aimY - _m_posY);
	} else {
		// 拖动模式：保持玩家朝向
		if (_m_playerNode) {
			_m_playerNode->setScale(_m_faceX < 0.0f ? -1.0f : 1.0f, 1.0f, 1.0f);
		}
		_updateWeaponTransform(_m_faceX, _m_faceY);
	}

	// ---- 攻击逻辑：攻击范围 + CD ----
	if (_m_weaponId < 0 || !monNode) return;

	float monX = monNode->getPosition().getX();
	float monY = monNode->getPosition().getY();
	float dx = monX - _m_posX;
	float dy = monY - _m_posY;
	float dist = std::sqrt(dx * dx + dy * dy);

	// 目标锁定：目标更换时重置CD为默认等待时间
	if (_m_attackTarget != target) {
		_m_attackTarget = target;
	}

	// CD递减(仅当已锁定目标且在攻击范围内时)
	if (_m_attackCdTimer > 0.0f) {
		_m_attackCdTimer -= deltaTime;
	}

	// 目标在攻击范围内且CD已冷却 -> 发起攻击，并重置CD
	if (_m_attackRange > 0.0f && dist <= _m_attackRange && _m_attackCdTimer <= 0.0f) {
		_spawnSkill(target);
		_m_attackCdTimer = _m_attackCd;
	}
}

// 武器位置与角度刷新：从玩家中心朝瞄准方向(aimX,aimY)、半径40的圆上放置武器，
// 武器直接指向瞄准方向(无仰角偏移)
void GamePlayer::_updateWeaponTransform(float aimX, float aimY)
{
	if (!_m_weaponNode) return;

	float len = std::sqrt(aimX * aimX + aimY * aimY);
	if (len <= 0.0001f) return;

	float nx = aimX / len;
	float ny = aimY / len;
	_m_weaponNode->setPosition(nx * 40.0f, ny * 40.0f, 0.0f);
	// 武器图标默认朝右(0°)，按瞄准方向旋转。
	// 引擎正交投影 top=-H/2,bottom=+H/2 => 世界+Y在屏幕上向下，
	// 因此直接用 atan2(ny,nx)：方向在上方(ny<0)负角指向上，下方(ny>0)正角指向下。
	float angle = std::atan2(ny, nx) * (180.0f / 3.14159265358979323846f);
	if (angle < 0.0f) angle += 360.0f;
	_m_weaponNode->setEulerAngles(0, 0, angle);
}

// 双发技能两箭并排总间距(像素)：以武器中心对称平分，主/副箭各偏移一半(±8)
static float doubleArrowGap() {return GlobalConfig::getSkillTableConfig(kSkillIdDouble)->value0;}

bool GamePlayer::applyAddition(int optionId)
{
    if(GameMgr::isSkillAddition(optionId)) return !hasSkill(optionId) && enableSkill(optionId);
    const auto* config=GlobalConfig::getAdditionConfig(optionId);
    if(!config) return false;
    const double ratio=config->value;
    switch(static_cast<EAdditionId>(optionId)) {
    case EAdditionId::AttackRange:
        // 按配表比例增加基础射程（每次5%），重复选择累加。
        _m_runBonus.attackRange += ratio;
        break;
    case EAdditionId::Attack: _m_runBonus.attack+=ratio;break;
    case EAdditionId::MoveSpeed: _m_runBonus.moveSpeed+=ratio;break;
    case EAdditionId::RecoverHp: {
        _playRecoveryAnimation();
        const int missing=std::max(0,getMaxHp()-getHp());
        // 固定回血卡可在满血或等待复活时确认，本次不恢复生命。
        if (!isAlive() || missing == 0) return true;
        static std::mt19937 random(std::random_device{}());
        const double factor=std::uniform_real_distribution<double>(GlobalConfig::rule("heal_min"),GlobalConfig::rule("heal_max"))(random);
        recoverHp(static_cast<int>(std::ceil(missing*factor)));return true;
    }
    case EAdditionId::Dodge: _m_runBonus.dodge+=ratio;break;
    case EAdditionId::AttackSpeed: _m_runBonus.attackSpeed+=ratio;break;
    case EAdditionId::Crit: _m_runBonus.crit+=ratio;break;
    default:return false;
    }
    _refreshStats();return true;
}

void GamePlayer::_playRecoveryAnimation()
{
    if (!_m_node) return;
    constexpr auto resource = "images/effect/ef-recovery/ef-recovery-atlas.atlas#";
    auto* atlas = SpriteResource::atlas(resource);
    if (!atlas) return;

    const float width = _m_node->getSize().getWidth() * 0.75f;
    auto* node = new Boo::Node2D("RecoverAnim");
    node->setPosition(0.0f, -20.0f, 0.0f);
    node->setSize(width, width * 212.0f / 150.0f);
    node->setAnchor(0.5f, 0.5f);
    _m_node->addChild(node);

    auto* sprite = dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"));
    auto* animation = dynamic_cast<UIFrameAnimation*>(node->addComponent("BattleFrameAnimation"));
    if (!sprite || !animation) {
        node->destroy();
        return;
    }
    sprite->setSizeMode(Boo::ESizeMode::Custom);
    std::vector<std::string> frames;
    _buildFrameList(resource, 9, frames);
    animation->play(0.08f, atlas, frames, false);
}

bool GamePlayer::hasSkill(int skillId) const
{
    switch (skillId) {
    case kSkillIdDouble: return _m_doubleEnabled;
    case kSkillIdPierce: return _m_pierceEnabled;
    case kSkillIdSplit: return _m_splitEnabled;
    default: return false;
    }
}

bool GamePlayer::enableSkill(int skillId)
{
    switch (skillId) {
    case kSkillIdDouble: _m_doubleEnabled = true; return true;
    case kSkillIdPierce: _m_pierceEnabled = true; return true;
    case kSkillIdSplit: _m_splitEnabled = true; return true;
    default: return false;
    }
}

// 通过GameMap统一创建技能(按武器id分发，技能参数取武器内嵌配置)
void GamePlayer::_spawnSkill(GameMonster* target)
{
	if (!target || !_m_skillConfig) return;
	GameMap* map = GameEntity::gameMap;
	if (!map || map->isJudgmentActive()) return;

    _m_attackWeaponBuff = 0;
    const auto* weapon = GlobalConfig::getWeaponConfig(_m_weaponId);
    if (weapon && getBuffId() != kBuffIdNone && weapon->buffId != getBuffId() &&
        GlobalConfig::getBuffConfig(weapon->buffId)) {
        static std::mt19937 random(std::random_device{}());
        if (std::bernoulli_distribution(GlobalConfig::rule("weapon_buff_probability"))(random)) {
            _m_attackWeaponBuff = weapon->buffId;
        }
    }

	// 技能起始位置：武器中心点(玩家位置 + 武器本地偏移，玩家节点无旋转/缩放可直接相加)
	float startX = _m_posX;
	float startY = _m_posY;
	if (_m_weaponNode) {
		startX += _m_weaponNode->getPosition().getX();
		startY += _m_weaponNode->getPosition().getY();
	}

	// 双发技能：主箭与副箭以武器中心对称并排(各偏移总间距一半)；
	// 单发时主箭不偏移，仍在武器中心。
	// 主箭用方向覆盖(武器中心->主目标)保证与副箭严格平行同向
	float mainOffX = 0.0f;
	float mainOffY = 0.0f;
	float dirX = 0.0f;
	float dirY = 0.0f;
	bool hasDir = false;
	if (_m_doubleEnabled) {
		Boo::Node2D* n = target->getNode2D();
		if (n) {
			float ax = n->getPosition().getX() - startX;
			float ay = n->getPosition().getY() - startY;
			float len = std::sqrt(ax * ax + ay * ay);
			if (len > 0.0001f) {
				dirX = ax / len;
				dirY = ay / len;
				hasDir = true;
				float half = doubleArrowGap() * 0.5f;
				mainOffX = -dirY * half;
				mainOffY = dirX * half;
			}
		}
	}
	GamePlayerSkill* main = map->spawnSkill(_m_weaponId, _m_skillConfig, this, target,
	                       startX + mainOffX, startY + mainOffY);
	if (main && hasDir) {
		// 双发主箭与副箭平行。
		main->setStraight(true, dirX, dirY);
	}
    if (main) main->tryJudgment();
    if (main && _m_attackWeaponBuff == kBuffIdWind) main->armWindWave();
    if (main && getBuffId() == kBuffIdWind && ++_m_windShots == 3) {
        _m_windShots = 0;
        main->armWindWave();
    }
	// 播放攻击音效
	Boo::audioManager->playSound("audios/player-attack.mp3");

	// 分散技能：主箭两侧±20度各发射一支直线箭
	_spawnSplitArrows(target, startX, startY);
	// 双发技能：主箭另一侧对称位置再发射一支箭
	_spawnDoubleArrow(target, startX, startY);
}

// 双发技能：主箭另一侧沿主箭方向垂直偏移总间距一半，与主箭以武器中心对称并排
// (全额伤害，每箭独立触发属性；与主箭平行同向直线飞行不追踪)
void GamePlayer::_spawnDoubleArrow(GameMonster* mainTarget, float startX, float startY)
{
	if (!_m_doubleEnabled) return;
	GameMap* map = GameEntity::gameMap;
	if (!map || !_m_skillConfig || !mainTarget) return;

	// 主箭方向：武器中心 -> 主目标当前位置(与主箭锁定朝向一致)
	Boo::Node2D* n = mainTarget->getNode2D();
	if (!n) return;
	float ax = n->getPosition().getX() - startX;
	float ay = n->getPosition().getY() - startY;
	float len = std::sqrt(ax * ax + ay * ay);
	if (len <= 0.0001f) return;
	float dirX = ax / len;
	float dirY = ay / len;
	// 并排偏移：主箭方向的垂直方向，取主箭偏移的相反一侧(对称平分)
	float half = doubleArrowGap() * 0.5f;
	float px = dirY * half;
	float py = -dirX * half;
	GamePlayerSkill* sub = map->spawnSkill(_m_weaponId, _m_skillConfig, this, mainTarget,
	                startX + px, startY + py, -1, 1.0f, EPlayerAttackSource::Main);
	if (sub) {
		// 与主箭平行同向直射
		sub->setStraight(true, dirX, dirY);
        sub->tryJudgment();
	}
}

// 分散：从同一发射点沿目标方向的±20度各发射一箭，独立结算伤害与Buff。
void GamePlayer::_spawnSplitArrows(GameMonster* mainTarget, float startX, float startY)
{
	if (!_m_splitEnabled || !_m_skillConfig || !mainTarget) return;
	GameMap* map = GameEntity::gameMap;
	Boo::Node2D* targetNode = mainTarget->getNode2D();
	if (!map || !targetNode) return;
	const float dx = targetNode->getPosition().getX() - startX;
	const float dy = targetNode->getPosition().getY() - startY;
	const float angle = std::atan2(dy, dx);
	for (float offset : {-GlobalConfig::getSkillTableConfig(kSkillIdSplit)->value0, GlobalConfig::getSkillTableConfig(kSkillIdSplit)->value0}) {
		const float radians = angle + offset * (3.14159265358979323846f / 180.0f);
		GamePlayerSkill* arrow = map->spawnSkill(_m_weaponId, _m_skillConfig, this, mainTarget,
		                                       startX, startY,static_cast<int>(std::ceil(getAttack()*GlobalConfig::getSkillTableConfig(kSkillIdSplit)->value1)));
		if (arrow) {
            arrow->setStraight(true, std::cos(radians), std::sin(radians));
            arrow->tryJudgment();
        }
	}
}

// 玩家受控开关：由GameLoad/GameMgr编排，禁用时Update跳过移动与地图居中
void GamePlayer::setControlEnabled(bool enabled)
{
	_m_controlEnabled = enabled;
}

void GamePlayer::setMoveState(float dx, float dy)
{
	// 松开时方向为(0,0)，据此判断是否在移动
	bool active = (dx != 0.0f) || (dy != 0.0f);
	_m_dirX = dx;
	_m_dirY = dy;
	_m_moving = active;

	// 切换行走/站立动画(循环播放)，仅在状态切换时重播，避免每帧重置
	bool wantWalk = active;
	if (_m_frameAnim && wantWalk != _m_animWalk) {
		_m_animWalk = wantWalk;
		if (wantWalk) {
			_playAnimation(_m_walkInterval, _m_walkFrames);
		} else {
			_playAnimation(_m_idleInterval, _m_idleFrames);
		}
	}
}

void GamePlayer::_playAnimation(float interval, const std::vector<std::string>& frames)
{
    if (!_m_frameAnim) return;
    if (_m_usesAtlas) _m_frameAnim->play(interval, _m_animationAtlas, frames, true);
    else _m_frameAnim->play(interval, frames, true);
}
