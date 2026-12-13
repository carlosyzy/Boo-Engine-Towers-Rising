#include "../../../core/sprite-resource.h"
#include "game-monster.h"
#include "game-monster-skill.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "../../../core/components/ui-frame-animation.h"
#include "../../../global/global-config.h"
#include "../../../global/global-data.h"
#include "../../game-entity.h"
#include "../player/game-player.h"
#include "../build/game-build.h"
#include "../game-map.h"
#include "../game-mgr.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

// 行走帧间隔兜底(配置未提供时使用)
static const float kWalkInterval = 0.08f;

// 攻击帧间隔兜底(配置未提供时使用)
static const float kAttackInterval = 0.1f;

// 玩家侦测距离：怪物攻击范围+该值内有玩家则放弃攻击建筑改为追击玩家(像素)
static const float kPlayerDetectDist = 150.0f;


// 无攻击帧时的兜底攻击时长(秒)
static const float kAttackMinDuration = 0.4f;

namespace {
constexpr float kWindStunDuration = 0.6f;
constexpr float kWindPushDuration = 0.16f;
constexpr float kWindPushDistance = 112.5f;

Boo::Node2D* createStatusMark(Boo::Node2D* parent, const char* name,
    const char* texture, float y, float width, float height)
{
    auto* node = new Boo::Node2D(name);
    node->setPosition(0.0f, y, 0.0f);
    node->setSize(width, height);
    node->setAnchor(0.5f, 0.5f);
    parent->addChild(node);
    if (auto* sprite = dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"))) {
        sprite->setSizeMode(Boo::ESizeMode::Custom);
        SpriteResource::apply(sprite, texture);
    }
    return node;
}
}


// 死亡后原地等待时间(秒)，到时销毁节点(生命条一起销毁)
static const float kDeadDelay = 0.5f;

// 受击击退：初速340px/s线性衰减、持续0.12秒，总位移约20px
static const float kKnockbackSpeed = 340.0f;
static const float kKnockbackDuration = 0.12f;

GameMonster::GameMonster(std::string name, Boo::Node* node, std::string uuid)
	: GameActor(name, node, uuid)
	, _m_bodyNode(nullptr)
	, _m_sprite(nullptr)
	, _m_frameAnim(nullptr)
	, _m_attackRange(0.0f)
	, _m_walkInterval(kWalkInterval)
	, _m_attackInterval(kAttackInterval)
	, _m_state(EMonsterState::Chase)
	, _m_attackTargetType(EMonsterTargetType::Build)
	, _m_attackTimer(0.0f)
	, _m_attackDuration(0.0f)
	, _m_damageDealt(false)
	, _m_attackAnimPlaying(false)
	, _m_deadTimer(0.0f)
	, _m_knockVX(0.0f)
	, _m_knockVY(0.0f)
	, _m_knockTimer(0.0f)
{
	_m_baseType = EObjectType::Monster;
	_m_displayName = "Monster";
}

GameMonster::~GameMonster() {}

void GameMonster::OnAwake()
{
	GameActor::OnAwake();
	// 加入entities怪物数组，场景销毁/怪物死亡时由OnDestroy移除
	if (_m_node) {
		_createBody();
	}
}

void GameMonster::OnEnable() {}

// 遭受攻击(重写)：基类结算伤害/属性/飘字，存活时附加受击击退
void GameMonster::beAttack(int damage, GameActor* attacker, bool applyAttackerBuffs, HitCrit crit, int extraBuffId)
{
    if (_m_dead || !GameEntity::canSimulateCombat()) return;
    if (crit != HitCrit::Judgment && GameEntity::gameMap &&
        GameEntity::gameMap->isJudgmentTarget(this)) return;
	GameActor::beAttack(damage, attacker, applyAttackerBuffs, crit, extraBuffId);
	if (_m_dead || !attacker || !_m_node) return;
    if (applyAttackerBuffs && attacker->getBaseType() == EObjectType::Player &&
        (attacker->getBuffId() == kBuffIdPurify || extraBuffId == kBuffIdPurify)) {
        _m_weakened = true;
        _m_knockTimer = 0.0f;
        _m_waterTickDamage = std::max(1, attacker->getAttack() / 10);
        if (_m_waterBubble) _m_waterBubbleRemaining = _m_waterBubbleDuration;
        else _startWaterBubble();
        return;
    }
    if (_m_stunRemaining > 0.0f || !attacker->getNode2D()) return;

	// 击退方向：攻击者 -> 怪物
	float dx = _m_node->getPosition().getX() - attacker->getNode2D()->getPosition().getX();
	float dy = _m_node->getPosition().getY() - attacker->getNode2D()->getPosition().getY();
	float len = std::sqrt(dx * dx + dy * dy);
	if (len <= 0.0001f) return;
	_m_knockVX = dx / len * kKnockbackSpeed;
	_m_knockVY = dy / len * kKnockbackSpeed;
	_m_knockTimer = kKnockbackDuration;
}

void GameMonster::applyWindStun(float dx, float dy)
{
    if (_m_dead || !_m_node) return;
    const auto& pos = _m_node->getPosition();
    _m_pushStartX = pos.getX();
    _m_pushStartY = pos.getY();
    const float extent = GlobalConfig::rule("map_half_extent");
    _m_pushEndX = std::clamp(_m_pushStartX + dx * kWindPushDistance, -extent, extent);
    _m_pushEndY = std::clamp(_m_pushStartY + dy * kWindPushDistance, -extent, extent);
    _m_stunRemaining = kWindPushDuration + kWindStunDuration;
    _m_knockTimer = 0.0f;
    _m_state = EMonsterState::Chase;
    _m_attackAnimPlaying = false;
    if (_m_frameAnim) _m_frameAnim->pause();
    if (!_m_stunMark) {
        _m_stunMark = createStatusMark(_m_node, "StunMark",
            "images/effect/ef-buff-3006/ef-buff-3006-atlas.atlas#enemy-buff-stun.png",
            _m_node->getSize().getHeight() * 0.5f - 8.0f,
            60.0f, 24.0f);
    }
    _m_stunMark->setActive(false);
}

void GameMonster::_updateWindStun(float deltaTime)
{
    _m_stunRemaining = std::max(0.0f, _m_stunRemaining - deltaTime);
    if (_m_stunRemaining < 0.000001f) _m_stunRemaining = 0.0f;
    const float pushElapsed = kWindPushDuration + kWindStunDuration - _m_stunRemaining;
    const float t = std::clamp(pushElapsed / kWindPushDuration, 0.0f, 1.0f);
    const float progress = t * (2.0f - t);
    const float x = std::lerp(_m_pushStartX, _m_pushEndX, progress);
    const float y = std::lerp(_m_pushStartY, _m_pushEndY, progress);
    _m_node->setPosition(x, y, y * 0.001f);
    const bool showStun = _m_stunRemaining > 0.0f && _m_stunRemaining <= kWindStunDuration;
    _m_stunMark->setActive(showStun);
    if (showStun) {
        const float elapsed = kWindStunDuration - _m_stunRemaining;
        _m_stunMark->setAngle(std::sin(elapsed * 19.0f) * 5.0f);
        const float pulse = 1.0f + 0.05f * std::sin(elapsed * 24.0f);
        _m_stunMark->setScale(pulse, pulse, 1.0f);
    }
    if (_m_stunRemaining == 0.0f) {
        playAnimation(_m_walkFrames, _m_walkInterval, true);
    }
}

void GameMonster::Update(float deltaTime)
{
	if (!GameMgr::applyBattleTime(deltaTime)) return;
	if (!_m_node) return;

	// 死亡状态：停止移动/攻击，原地等待kDeadDelay秒后销毁(生命条随怪物一起销毁)
	if (_m_dead) {
		_m_deadTimer += deltaTime;
		if (_m_deadTimer >= kDeadDelay) {
			destroyLifeBar();
			// 掉落已在死亡判定时生成，避免结算先于延迟销毁漏收奖励。
			_m_node->destroy(); // 触发OnDestroy
		}
		return;
	}

    if (GameEntity::gameBuild && !GameEntity::gameBuild->isAlive()) {
        if (_m_state != EMonsterState::Standing) {
            _m_state = EMonsterState::Standing;
            if (_m_stunMark) _m_stunMark->setActive(false);
            if (!_m_walkFrames.empty()) playAnimation({_m_walkFrames.front()}, _m_walkInterval, false);
        }
        return;
    }
    if(!GameEntity::canSimulateCombat()) return;
    if (GameEntity::gameMap && GameEntity::gameMap->isJudgmentTarget(this)) return;
    if (_m_stunRemaining > 0.0f) {
        _updateWindStun(deltaTime);
        return;
    }

	// 定身(雷电等效果)：不可移动/攻击，原地保持
	if (isFrozen()) return;
    _m_cooldown = std::max(0.0f, _m_cooldown - deltaTime);

	// 受击击退：沿击退方向快速后退，速度线性衰减到0(与追踪移动叠加形成顿挫感)
	if (_m_knockTimer > 0.0f) {
		_m_knockTimer -= deltaTime;
		float f = std::max(_m_knockTimer, 0.0f) / kKnockbackDuration;
		float kx = _m_node->getPosition().getX() + _m_knockVX * f * deltaTime;
		float ky = _m_node->getPosition().getY() + _m_knockVY * f * deltaTime;
		_m_node->setPosition(kx, ky, ky * 0.001f);
	}

    if (_m_waterBubble) return;

	float mx = _m_node->getPosition().getX();
	float my = _m_node->getPosition().getY();

	GamePlayer* player = GameEntity::gamePlayer;
	GameBuild* build = GameEntity::gameBuild;

	// 玩家信息(死亡/不存在时不可作为目标)
	float px = 0.0f, py = 0.0f;
	bool playerValid = false;
	if (player && player->isAlive() && player->getNode2D()) {
		px = player->getNode2D()->getPosition().getX();
		py = player->getNode2D()->getPosition().getY();
		playerValid = true;
	}

	// 攻击阶段：停止移动，动画中段造成伤害，播完后重新检测
	if (_m_state == EMonsterState::Attack) {
		_m_attackTimer += deltaTime;
		if (!_m_damageDealt && _m_attackTimer >= float(_m_attackFrames.size() / 2) * _m_attackInterval) {
			_m_damageDealt = true;
            _dealAttack();
		}
		if (_m_attackTimer < _m_attackDuration) return;
		if (_m_frameAnim && _m_type != 2) {
            if (!_m_attackFrames.empty()) playAnimation({_m_attackFrames.back()}, _m_attackInterval, true);
            _m_frameAnim->pause();
        }
        // 攻击完毕：回到追踪状态，本帧重新检测目标
		_m_state = EMonsterState::Chase;
	}

	// 目标决策：
	// 1. 玩家在怪物攻击范围+150内 → 放弃攻击建筑，改为追击玩家
	// 2. 否则首要目标为建筑物，距离建筑150内发起攻击
	// 3. 建筑已摧毁且玩家不在范围 → 追击玩家
	float tx = 0.0f, ty = 0.0f;         // 当前目标位置
	float stopDist = 0.0f;              // 到达该距离发起攻击
	bool targetPlayer = false;

	if (playerValid) {
		float ddx = px - mx;
		float ddy = py - my;
		float detect = _m_attackRange + kPlayerDetectDist;
		if (ddx * ddx + ddy * ddy <= detect * detect) {
			targetPlayer = true;
			tx = px; ty = py; stopDist = _m_attackRange;
		}
	}
	if (!targetPlayer) {
		if (build && build->isAlive() && build->getNode2D()) {
			tx = build->getNode2D()->getPosition().getX();
			ty = build->getNode2D()->getPosition().getY();
			stopDist = kBuildAttackDist;
		} else if (playerValid) {
			targetPlayer = true;
			tx = px; ty = py; stopDist = _m_attackRange;
		} else {
			return; // 无可攻击目标：原地待机
		}
	}

	float dx = tx - mx;
	float dy = ty - my;
	float dist = std::sqrt(dx * dx + dy * dy);

	// 距离到达攻击距离则停止移动，开始攻击(锁定目标类型)
	if (dist <= stopDist) {
		_m_attackTargetType = targetPlayer ? EMonsterTargetType::Player : EMonsterTargetType::Build;
        if (_m_bodyNode) _m_bodyNode->setScale(dx < 0 ? -1.0f : 1.0f, 1.0f, 1.0f);
        if (_m_cooldown <= 0) _startAttack();
		return;
	}

	// 追踪移动：从攻击切回时恢复行走动画
	if (_m_attackAnimPlaying) {
		_m_attackAnimPlaying = false;
		playAnimation(_m_walkFrames, _m_walkInterval, true);
	}

	// 朝目标移动
	if (dist > 0.0001f) {
		float nx = dx / dist;
		float ny = dy / dist;
		float move = (float)_m_moveSpeed * deltaTime;
		float ny2 = my + ny * move;
		_m_node->setPosition(mx + nx * move, ny2, ny2 * 0.001f);
		// 面向目标：目标在左侧时水平翻转
		if (_m_bodyNode) {
			_m_bodyNode->setScale(nx < 0.0f ? -1.0f : 1.0f, 1.0f, 1.0f);
		}
	}
}

namespace {
constexpr auto kWaterBubbleFrames = "images/effect/ef-buff-3005/ef-buff-3005-atlas.atlas#";
constexpr float kWaterLiftHeight = 20.0f;
constexpr float kWaterTickInterval = 0.25f;
constexpr float kWaterTransitionFraction = 0.25f;
// The circular shell in the held frame spans about 144 px of its 192 px canvas.
constexpr float kWaterShellDiameterRatio = 144.0f / 192.0f;
constexpr float kWaterBodyClearance = 1.04f;
}

void GameMonster::_startWaterBubble()
{
    _m_waterBubbleDuration = static_cast<float>(GlobalConfig::buffValue(kBuffIdPurify, "bubble_duration"));
    if (!_m_bodyNode || _m_waterBubbleDuration <= 0.0f || !SpriteResource::atlas(kWaterBubbleFrames)) return;

    auto* node = new Boo::Node2D("WaterBubble");
    // Use the union of visible walk-frame pixels so the bubble fits the whole
    // animation without changing size or shifting between frames.
    float left = 1.0f, top = 1.0f, right = 0.0f, bottom = 0.0f;
    if (_m_animationAtlas) {
        for (const auto& name : _m_walkFrames) {
            const auto& frame = _m_animationAtlas->getAtlasFrame(name);
            if (frame.sourceWidth <= 0 || frame.sourceHeight <= 0 ||
                frame.sourceColorWidth <= 0 || frame.sourceColorHeight <= 0) continue;
            left = std::min(left, float(frame.sourceColorX) / frame.sourceWidth);
            top = std::min(top, float(frame.sourceColorY) / frame.sourceHeight);
            right = std::max(right, float(frame.sourceColorX + frame.sourceColorWidth) / frame.sourceWidth);
            bottom = std::max(bottom, float(frame.sourceColorY + frame.sourceColorHeight) / frame.sourceHeight);
        }
    }
    const auto& bodySize = _m_bodyNode->getSize();
    const auto& bodyScale = _m_bodyNode->getScale();
    const float canvasWidth = bodySize.getWidth() * bodyScale.getX();
    const float canvasHeight = bodySize.getHeight() * bodyScale.getY();
    const auto& actorSize = _m_node->getSize();
    float visibleWidth = actorSize.getWidth();
    float visibleHeight = actorSize.getHeight();
    _m_waterBubbleOffsetX = 0.0f;
    _m_waterBubbleOffsetY = 0.0f;
    if (right > left && bottom > top) {
        visibleWidth = (right - left) * std::abs(canvasWidth);
        visibleHeight = (bottom - top) * std::abs(canvasHeight);
        _m_waterBubbleOffsetX = ((left + right) * 0.5f - 0.5f) * canvasWidth;
        _m_waterBubbleOffsetY = (0.5f - (top + bottom) * 0.5f) * canvasHeight;
    }
    const float diameter = std::hypot(visibleWidth, visibleHeight) * kWaterBodyClearance / kWaterShellDiameterRatio;
    node->setAnchor(0.5f, 0.5f);
    node->setSize(diameter, diameter);
    _m_node->addChild(node);
    _m_waterBubble = dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"));
    if (!_m_waterBubble) {
        node->destroy();
        return;
    }
    _m_waterBubble->setSizeMode(Boo::ESizeMode::Custom);
    _m_waterBubbleElapsed = 0.0f;
    _m_waterBubbleRemaining = _m_waterBubbleDuration;
    _m_waterTickElapsed = 0.0f;
    _m_waterBubbleFrame = -1;
    if (_m_state == EMonsterState::Attack) {
        _m_state = EMonsterState::Chase;
        _m_attackAnimPlaying = false;
        playAnimation(_m_walkFrames, _m_walkInterval, true);
    }
    if (_m_frameAnim) _m_frameAnim->setPlaybackSpeed(0.5f);
    _updateWaterBubble(0.0f);
}

void GameMonster::_updateWaterBubble(float deltaTime)
{
    auto* node = static_cast<Boo::Node2D*>(_m_waterBubble->getNode());
    if (!_m_dead && GameEntity::canSimulateCombat()) {
        _m_waterTickElapsed += std::min(deltaTime, _m_waterBubbleRemaining);
        while (!_m_dead && _m_waterTickElapsed + 0.000001f >= kWaterTickInterval) {
            _m_waterTickElapsed = std::max(0.0f, _m_waterTickElapsed - kWaterTickInterval);
            beAttack(_m_waterTickDamage);
        }
    }
    _m_waterBubbleRemaining = std::max(0.0f, _m_waterBubbleRemaining - deltaTime);
    if (_m_dead || GameEntity::gameState == EGameState::Result || _m_waterBubbleRemaining <= 0.0f) {
        _m_bodyNode->setPosition(0.0f, 0.0f, 0.0f);
        if (_m_frameAnim) _m_frameAnim->setPlaybackSpeed(1.0f);
        _m_waterBubble = nullptr;
        node->destroy();
        return;
    }

    const float transitionTime = _m_waterBubbleDuration * kWaterTransitionFraction;
    if (_m_waterBubbleElapsed < transitionTime) {
        _m_waterBubbleElapsed = std::min(transitionTime, _m_waterBubbleElapsed + deltaTime);
    }
    if (_m_waterBubbleRemaining < transitionTime) {
        // 刷新期间保留当前帧和高度，接近结束时继续原来的落地动画。
        _m_waterBubbleElapsed = std::max(_m_waterBubbleElapsed, _m_waterBubbleDuration - _m_waterBubbleRemaining);
    }
    const float progress = _m_waterBubbleElapsed / _m_waterBubbleDuration;
    const float rise = std::min(1.0f, progress / kWaterTransitionFraction);
    const float fall = std::max(0.0f, (progress - (1.0f - kWaterTransitionFraction)) / kWaterTransitionFraction);
    const float lift = kWaterLiftHeight * rise * (2.0f - rise) * (1.0f - fall * fall);
    _m_bodyNode->setPosition(0.0f, lift, 0.0f);
    node->setPosition(_m_waterBubbleOffsetX, lift + _m_waterBubbleOffsetY, 0.0f);

    int frame = 5;
    if (rise < 1.0f) frame = std::min(4, static_cast<int>(rise * 5));
    else if (fall > 0.0f) frame = 6 + std::min(3, static_cast<int>(fall * 4));
    if (frame != _m_waterBubbleFrame) {
        SpriteResource::apply(_m_waterBubble, kWaterBubbleFrames + std::to_string(frame) + ".png");
        _m_waterBubbleFrame = frame;
    }
}

void GameMonster::LateUpdate(float deltaTime)
{
    if (!GameMgr::applyBattleTime(deltaTime)) return;
    if (_m_waterBubble) _updateWaterBubble(deltaTime);
}

void GameMonster::OnDisable() {}

void GameMonster::OnDestroy()
{
	// 怪物销毁(死亡或场景退出)时从entities数组中移除，避免悬空指针
	GameEntity::removeMonster(this);
}

// 死亡：标记状态(beAttack已置_m_dead)、移出entities数组；
// 状态改为死亡，停止移动原地等待kDeadDelay秒后销毁(生命条随怪物一起销毁)
void GameMonster::_onDeath()
{
	_m_dead = true;
	_m_deadTimer = 0.0f;
    if (_m_stunMark) _m_stunMark->setActive(false);
	// Count and roll on this exact death, before any other monster changes the counter.
    if (GameEntity::gameState == EGameState::Gaming) {
        ++GameEntity::battleReport.kills;
        GlobalData::addTaskKill();
        const RewardItem extra = GameMgr::rollExtraReward(GlobalData::totalMonsterKills);
        if (GameEntity::gameMap && _m_node) {
            GameEntity::gameMap->spawnExpBalls(_m_node->getPosition().getX(),
                _m_node->getPosition().getY(), 1 + (std::rand() % 2), extra);
        }
    }
	// 暂停序列帧动画：死亡定格在当前帧，0.5s销毁倒计时期间保持不动
	if (_m_frameAnim) {
		_m_frameAnim->pause();
	}
	// 立即移出怪物数组：不再被选中为目标/被遍历
	GameEntity::removeMonster(this);
	// 通知地图：所属出生点存活数-1，该点怪物全部死亡时移除引导线
	if (GameEntity::gameMap) {
		GameEntity::gameMap->onMonsterDead(this);
	}
}

// 创建显示子节点结构
void GameMonster::_createBody()
{
	if (!_m_node) return;

	// 显示子节点：绑定UISprite(尺寸跟随节点)与帧动画组件
	_m_bodyNode = new Boo::Node2D("Sprite");
	_m_bodyNode->setPosition(0.0f, 0.0f, 0.0f);
	_m_bodyNode->setAnchor(0.5f, 0.5f);
	_m_node->addChild(_m_bodyNode);

	_m_sprite = dynamic_cast<Boo::UISprite*>(_m_bodyNode->addComponent("UISprite"));
	if (_m_sprite) {
		// _m_sprite->setMaterial("shader/ui.mtl");
		_m_sprite->setSizeMode(Boo::ESizeMode::Custom);
	}

	_m_frameAnim = dynamic_cast<UIFrameAnimation*>(_m_bodyNode->addComponent("BattleFrameAnimation"));
	if (_m_frameAnim) _m_frameAnim->setPlaybackBlocked([this] { return isAlive() && isFrozen(); });
}

// 初始化怪物：根据id读取怪物配置，初始化数值属性、尺寸与行走/攻击动画
void GameMonster::init(int id, GameUILifeBar* lifeBar, int hpOverride, int atkOverride)
{
	const MonsterConfig* config = GlobalConfig::getMonsterConfig(id);
	if (!config) {
		LOGE("[TowersRising:GameMonster]::init - Monster config not found (id=%d)", id);
		return;
	}
	_m_id = id;

	// 生命条：top节点下怪物红色进度条(首次受击显示)
	setLifeBar(lifeBar);

	// 怪物表不再保存战斗数值；所有实例必须由关卡预算提供。
	if (hpOverride <= 0 || atkOverride <= 0) {
		LOGE("[TowersRising:GameMonster]::missing wave budget for id=%d",id);return;
	}
	initStats(atkOverride, hpOverride, config->moveSpeed);
	_m_attackRange = config->attackRange;
    _m_type = config->type;
    _m_maxAttackDistance = config->maxAttackDistance;
    _m_attackCd = config->attackCd;
    _m_cooldown = 0;

	// 碰撞使用可见体型；显示子节点使用反推后的完整画布尺寸。
	if (_m_node && config->bodyWidth > 0 && config->bodyHeight > 0) {
		_m_node->setSize(config->bodyWidth, config->bodyHeight);
	}
	if (_m_bodyNode && config->width > 0 && config->height > 0) {
		_m_bodyNode->setSize(config->width, config->height);
	}

	// 本关怪物图集已预载；图集帧数组只保存帧名。
	_m_usesAtlas = config->frameWalkRes.find('#') != std::string::npos;
	_m_animationAtlas = _m_usesAtlas ? SpriteResource::atlas(config->frameWalkRes) : nullptr;
	_buildFrameList(config->frameWalkRes, config->frameWalkNum, _m_walkFrames);
	_buildFrameList(config->frameAttackRes, config->frameAttackNum, _m_attackFrames);
	_m_walkInterval = config->frameWalkInterval > 0.0f ? config->frameWalkInterval : kWalkInterval;
	_m_attackInterval = config->frameAttackInterval > 0.0f ? config->frameAttackInterval : kAttackInterval;
	playAnimation(_m_walkFrames, _m_walkInterval, true);

	// AI状态重置：从追踪开始
	_m_state = EMonsterState::Chase;
	_m_attackTimer = 0.0f;
	_m_damageDealt = false;
	_m_attackAnimPlaying = false;


}

// 开始攻击：停止移动，切换攻击动画。
// 动画用循环模式播放(非循环模式播放完会销毁显示节点)，实际时长由计时器控制，
// 动画中段造成伤害，播完后由Update重新检测移动还是再次攻击
void GameMonster::_startAttack()
{
	_m_state = EMonsterState::Attack;
	_m_attackTimer = 0.0f;
	_m_damageDealt = false;
	_m_cooldown = _m_attackCd;
    _m_attackDuration = _m_attackFrames.empty() ? kAttackMinDuration : float(_m_attackFrames.size() - 1) * _m_attackInterval;
    if (_m_type == 2) { _m_attackDuration = 0; _m_damageDealt = true; _dealAttack(); return; }
	_m_attackAnimPlaying = true;
	playAnimation(_m_attackFrames, _m_attackInterval, true);
}

// 播放帧动画
void GameMonster::playAnimation(const std::vector<std::string>& frames, float interval, bool loop)
{
	if (_m_frameAnim) {
		if (_m_usesAtlas) _m_frameAnim->play(interval, _m_animationAtlas, frames, loop);
		else _m_frameAnim->play(interval, frames, loop);
	}
}

void GameMonster::_buildFrameList(const std::string& base, int count, std::vector<std::string>& out)
{
	out.clear();
	for (int i = 0; i < count; i++) {
		out.push_back(SpriteResource::frameName(SpriteResource::frame(base, i)));
	}
}
void GameMonster::_dealAttack()
{
    if (_m_waterBubble) return;
    GameActor* target = _m_attackTargetType == EMonsterTargetType::Player
        ? static_cast<GameActor*>(GameEntity::gamePlayer) : static_cast<GameActor*>(GameEntity::gameBuild);
    if (!target || !target->isAlive() || !target->getNode2D()) return;
    auto pos = target->getNode2D()->getPosition();
    auto origin = _m_node->getPosition();
    float dx = pos.getX()-origin.getX(), dy = pos.getY()-origin.getY();
    const int damage = _m_weakened
        ? static_cast<int>(_m_attack * GlobalConfig::buffValue(kBuffIdPurify, "damage_ratio"))
        : _m_attack;
    if (_m_type == 0) {
        float range = _m_attackTargetType == EMonsterTargetType::Player ? _m_attackRange : kBuildAttackDist;
        if (dx*dx+dy*dy <= range*range) target->beAttack(damage, this);
        return;
    }
    if (!_m_node->getParent()) return;
    auto* node = new Boo::Node2D("MonsterSkill");
    _m_node->getParent()->addChild(node);
    node->setPosition(origin.getX(), origin.getY(), origin.getY()*0.001f);
    auto* skill = dynamic_cast<GameMonsterSkill*>(node->addComponent("GameMonsterSkill"));
    if (skill) skill->init(dx, dy, damage, _m_maxAttackDistance, _m_attackTargetType == EMonsterTargetType::Player, _m_id);
}
