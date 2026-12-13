#include "game-actor.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "buff-base.h"
#include "../ui/game-ui-life-bar.h"
#include "../buff/game-buff-burn.h"
#include "../buff/game-buff-slow.h"
#include "../buff/game-buff-lightning.h"
#include "../game-map.h"
#include "../../game-entity.h"
#include "../../../global/global-config.h"
#include "../../../global/global-data.h"
#include <algorithm>
#include <random>

GameActor::GameActor(std::string name, Boo::Node* node, std::string uuid)
	: GameObject(name, node, uuid)
	, _m_node(nullptr)
	, _m_id(-1)
	, _m_baseType(EObjectType::None)
	, _m_initMaxHp(0)
	, _m_maxHp(0)
	, _m_hp(0)
	, _m_initAttack(0)
	, _m_attack(0)
	, _m_initMoveSpeed(0)
	, _m_moveSpeed(0)
	, _m_dead(false)
	, _m_frozenCount(0)
	, _m_displayName("GameActor")
	, _m_lifeBar(nullptr)
	, _m_buffId(kBuffIdNone)
	, _m_burn(nullptr)
	, _m_slow(nullptr)
	, _m_lightning(nullptr)
{
}

GameActor::~GameActor() {}

void GameActor::OnAwake()
{
	_m_node = dynamic_cast<Boo::Node2D*>(getNode());
	// Buff组件不在此创建：用到时由 _getXxx 惰性创建一次并复用(避免未用到也占用内存)
}

// 初始化属性：初始值=当前值
void GameActor::initStats(int attack, int hp, int moveSpeed)
{
	_m_initAttack = attack;
	_m_attack = attack;
	_m_initMaxHp = hp;
	_m_maxHp = hp;
	_m_hp = hp;
	_m_initMoveSpeed = moveSpeed;
	_m_moveSpeed = moveSpeed;
}

// 属性加成：当前 += 初始 * 加成比例
void GameActor::applyBonus(float attackRatio, float hpRatio, float moveSpeedRatio)
{
	_m_attack += (int)(_m_initAttack * attackRatio);
	_m_maxHp += (int)(_m_initMaxHp * hpRatio);
	_m_hp += (int)(_m_initMaxHp * hpRatio);
	_m_moveSpeed += (int)(_m_initMoveSpeed * moveSpeedRatio);
}

// Buff概率判定用随机数(0~1)
static float _buffRand01()
{
	static std::mt19937 rng(std::random_device{}());
	std::uniform_real_distribution<float> dist(0.0f, 1.0f);
	return dist(rng);
}

// 暴击参数(3003，无自定义组件，数值写死在结算处)：30%概率触发，伤害x2

void GameActor::beAttack(int damage, GameActor* attacker, bool applyAttackerBuffs, HitCrit crit, int extraBuffId)
{
	if (_m_dead || !GameEntity::canSimulateCombat()) return;

    const int selectedBuffId = attacker ? attacker->getBuffId() : 0;
    const auto hasBuff = [=](int id) {
        return selectedBuffId == id || extraBuffId == id;
    };

	// 玩家受击音效(仅玩家被攻击时播放，怪物不播)
	if (getBaseType() == EObjectType::Player) {
		Boo::audioManager->playSound("audios/hit.mp3");
	}

	// 允许触发攻击者Buff的命中才判定暴击与命中附效。
	bool critTriggered = false;
    if (getBaseType() == EObjectType::Player && _buffRand01() < getDodgeChance()) {
        ++GameEntity::battleReport.dodges;
        _spawnLifeChangeHint(0, false, false, true);
        return; // A true dodge prevents damage and all on-hit effects, including leech.
    }
	if (applyAttackerBuffs) {
		// 暴击Buff使用原有30%基准，角色/武器/局内概率加成仍叠加。
		if (attacker) {
            const bool playerAttack = attacker->getBaseType() == EObjectType::Player;
            float probability = playerAttack ? attacker->getCritChance() : 0.0f;
            if (playerAttack && extraBuffId == kBuffIdCrit && selectedBuffId != kBuffIdCrit) {
                probability += GlobalConfig::buffValue(kBuffIdCrit, "crit_chance") - GlobalData::getCritRate();
            }
            if (!playerAttack && attacker->getBuffId() == kBuffIdCrit)
                probability = GlobalConfig::buffValue(kBuffIdCrit,"crit_chance");
			if (crit == HitCrit::Critical || crit == HitCrit::Judgment ||
                (crit == HitCrit::Roll && _buffRand01() < std::clamp(probability, 0.0f, 1.0f))) {
				damage = (int)(damage * GlobalConfig::rule("crit_multiplier"));
				critTriggered = true;
			}
		}
	}

    if (applyAttackerBuffs && attacker && hasBuff(kBuffIdLeech) &&
        attacker->getBaseType() == EObjectType::Player && _m_baseType == EObjectType::Monster &&
        GameEntity::gameMap && _m_node) {
        const auto& pos = _m_node->getPosition();
        GameEntity::gameMap->spawnRecoveryBeams(pos.getX(), pos.getY());
    }

    auto& report = GameEntity::battleReport;
    if (damage > 0) {
        const int appliedDamage = std::min(_m_hp, damage);
        if (_m_baseType == EObjectType::Player) report.playerDamageTaken += appliedDamage;
        if (_m_baseType == EObjectType::Build) report.buildingDamageTaken += appliedDamage;
        if (critTriggered && attacker && attacker->getBaseType() == EObjectType::Player &&
            _m_baseType == EObjectType::Monster) ++report.criticalHits;
    }
	_m_hp -= damage;
	// 受击特效 + 掉血飘字；闪避不受伤害时不显示
	if (GameEntity::gameMap && _m_node) {
		GameEntity::gameMap->spawnHitEffect(
			_m_node->getPosition().getX(), _m_node->getPosition().getY(), _m_baseType,
			attacker ? attacker->getBuffId() : 0);
		_spawnLifeChangeHint(damage, false, critTriggered);
	}
	// 生命条：首次受击激活显示，之后一直显示并更新进度
	if (_m_lifeBar) {
		_m_lifeBar->setHp(_m_hp, _m_maxHp);
	}
	if (_m_hp <= 0) {
		_m_hp = 0;
		_m_dead = true;
		_onDeath();
		// 目标死亡也可触发雷电(射线从尸体位置发出，0.5s销毁窗口内位置有效)
		if (attacker && applyAttackerBuffs && hasBuff(kBuffIdLightning)) {
			GameBuffLightning* lightning = _getLightning();
			if (lightning) {
				lightning->trigger(damage);
			}
		}
	} else if (attacker && applyAttackerBuffs) {
		// 目标未死亡：应用攻击者的持续性Buff(灼烧/迟钝/雷电挂载到自身，仅主攻击触发)
		_applyAttackBuffs(selectedBuffId, damage);
        if (extraBuffId != 0 && extraBuffId != selectedBuffId) {
            _applyAttackBuffs(extraBuffId, damage);
        }
	}
}

// 恢复生命：飘字按请求恢复量显示(绿色+N)，血量累加做最大值封顶
void GameActor::recoverHp(int hp)
{
	if (_m_dead || hp <= 0) return;
	_m_hp += hp;
	if (_m_hp > _m_maxHp) _m_hp = _m_maxHp;


	_spawnLifeChangeHint(hp, true);
	if (_m_lifeBar) {
		_m_lifeBar->setBarVisible(true);
		_m_lifeBar->setHp(_m_hp, _m_maxHp);
	}
}

// 应用攻击者的持续性Buff(目标未死亡时由beAttack调用)：
// 灼烧/迟钝/雷电为常驻组件(创建实体时已挂载)，这里只触发对应组件重置参数
void GameActor::_applyAttackBuffs(int buffId, int damage)
{
	switch (buffId) {
		case kBuffIdBurn: {
			// 灼烧：重置剩余次数(灼烧中不重置间隔计时，未灼烧从0开始计)
			GameBuffBurn* burn = _getBurn();
			if (burn) burn->trigger();
			break;
		}
		case kBuffIdSlow: {
			// 禁锢只作用于被命中的怪物，重复命中刷新持续时间。
			if (getBaseType() != EObjectType::Monster) break;
			GameBuffSlow* slow = _getSlow();
			if (slow) slow->trigger();
			break;
		}
		case kBuffIdLightning: {
			// 雷电：立即结算范围伤害并重置存活计时
			GameBuffLightning* lightning = _getLightning();
			if (lightning) lightning->trigger(damage);
			break;
		}
		default:
			break;
	}
}

// ---- 惰性获取Buff组件：用到时才创建并初始化一次，后续复用 ----
// 每个buff先创建专属空子节点(名字与buff功能对应)挂到实体根节点下，
// 节点尺寸与宿主实体一致(效果节点按此尺寸适配)，组件挂在该节点上

GameBuffBurn *GameActor::_getBurn()
{
	if (!_m_burn && _m_node) {
		Boo::Node2D* buffNode = new Boo::Node2D("BuffBurn");
		buffNode->setSize(_m_node->getSize().getWidth(), _m_node->getSize().getHeight());
		_m_node->addChild(buffNode);
		_m_burn = dynamic_cast<GameBuffBurn*>(buffNode->addComponent("GameBuffBurn"));
		if (_m_burn) {
			_m_burn->init(this);
		}
	}
	return _m_burn;
}

GameBuffSlow *GameActor::_getSlow()
{
	if (!_m_slow && _m_node) {
		Boo::Node2D* buffNode = new Boo::Node2D("BuffSlow");
		buffNode->setSize(_m_node->getSize().getWidth(), _m_node->getSize().getHeight());
		_m_node->addChild(buffNode);
		_m_slow = dynamic_cast<GameBuffSlow*>(buffNode->addComponent("GameBuffSlow"));
		if (_m_slow) {
			_m_slow->init(this);
		}
	}
	return _m_slow;
}

GameBuffLightning *GameActor::_getLightning()
{
	if (!_m_lightning && _m_node) {
		Boo::Node2D* buffNode = new Boo::Node2D("BuffLightning");
		buffNode->setSize(_m_node->getSize().getWidth(), _m_node->getSize().getHeight());
		_m_node->addChild(buffNode);
		_m_lightning = dynamic_cast<GameBuffLightning*>(buffNode->addComponent("GameBuffLightning"));
		if (_m_lightning) {
			_m_lightning->init(this);
		}
	}
	return _m_lightning;
}

// 在生命条上方25像素处提示生命变化；GameMap过滤怪物普通伤害，怪物暴击只显示“暴击”。
void GameActor::_spawnLifeChangeHint(int value, bool add, bool crit, bool dodge)
{
	if (!GameEntity::gameMap || !_m_node) return;
	// 血条位置：玩家/怪物在头顶+12(条高6/2+偏移6)，建筑在实体Y+150
	float entityY = _m_node->getPosition().getY();
	float entityH = _m_node->getSize().getHeight();
	float barY;
	if (_m_baseType == EObjectType::Build) {
		barY = entityY + 150.0f;
	} else {
		barY = entityY + entityH * 0.5f + 12.0f;
	}
	GameEntity::gameMap->spawnLifeHint(
		_m_node->getPosition().getX(), barY + 25.0f, value, _m_baseType, add, crit, dodge);
}

// 销毁生命条节点并解除引用(怪物死亡时调用)
void GameActor::destroyLifeBar()
{
	if (!_m_lifeBar) return;
	GameUILifeBar* bar = _m_lifeBar;
	_m_lifeBar = nullptr;
	Boo::Node* node = bar->getNode();
	if (node) {
		node->destroy();
	}
}
