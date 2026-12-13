#include "../../../global/global-config.h"
#include "../game-mgr.h"
#include "../../game-entity.h"
#include "../../../core/sprite-resource.h"
#include "game-buff-lightning.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "../base/game-actor.h"
#include "../monster/game-monster.h"
#include "../../game-entity.h"
#include "../game-map.h"
#include "../../../core/components/ui-frame-animation.h"
#include <cmath>
#include <algorithm>

// 雷电效果存活时长(秒)：一次性效果，触发时展示并定身相关目标，0.2秒后消失
static const float kLightningDuration = 0.2f;

// 雷电参数(数值来自 XLSX Buff 表)：连带160像素内最近的3只怪物，各受本次伤害10%的伤害

// 雷电射线贴图(单图，原图200x37，纯黑像素已处理为透明)：Custom模式拉伸，
// 宽度=两端点距离(主目标中心->额外目标中心)，高度=图原始高度
static const char* kLightningRayRes = "images/effect/ef-buff-3002/ef-buff-3002-atlas.atlas#image.png";
static const float kLightningRayImgW = 200.0f;
static const float kLightningRayImgH = 37.0f;

// 雷电劈中序列帧动效：0-6共7帧(150x150)，帧间隔0.08秒(一轮约0.56秒)，
// 播放一次后节点由UIFrameAnimation自动销毁(每次触发新建节点)
static const char* kLightningAnimRes = "images/effect/ef-buff-3002/ef-buff-3002-atlas.atlas#";
static const int kLightningAnimFrames = 7;
static const float kLightningAnimInterval = 0.08f;
static const float kLightningAnimScale = 1.0f;   // 动效尺寸=宿主实体短边(保正方形比例)

GameBuffLightning::GameBuffLightning(std::string name, Boo::Node *node, std::string uuid)
	: BuffBase(name, node, uuid)
	, _m_target(nullptr)
	, _m_damage(0)
	, _m_lifeTimer(0.0f)
{
}

GameBuffLightning::~GameBuffLightning() {}

// 雷电：一次性效果，触发时定位射线(不再刷新)，计时归零后隐藏全部射线(常驻不销毁)
void GameBuffLightning::Update(float deltaTime)
{
    if (!GameMgr::applyBattleTime(deltaTime)) return;
    if(!GameEntity::canSimulateCombat()) return;
	_m_triggerCooldown = std::max(0.0f, _m_triggerCooldown - deltaTime);
	if (_m_lifeTimer > 0.0f)
	{
		_m_lifeTimer -= deltaTime;
		if (_m_lifeTimer < 0.0f) {
			_m_lifeTimer = 0.0f;
			_hideAllRays();
		}
	}
}

void GameBuffLightning::OnDestroy()
{
	// 射线节点挂在map的top节点下(不在buff节点下)，buff节点销毁时需主动销毁射线
	for (Boo::Node2D* ray : _m_rays) {
		if (ray) {
			ray->destroy();
		}
	}
	_m_rays.clear();
	_m_rayTargets.clear();
	_m_target = nullptr;
}

// 初始化：记录目标(常驻组件，创建实体时挂载)
void GameBuffLightning::init(GameActor *target)
{
	_m_target = target;
	_m_triggerCooldown = 0.0f;
	_m_damage = 0;
	_m_lifeTimer = 0.0f;
}

// 触发雷电：立即结算范围伤害并重置存活计时，显示射线
void GameBuffLightning::trigger(int damage)
{
	if (!_m_target || _m_triggerCooldown > 0.0f) return;
	_m_triggerCooldown = 0.1f;
	_m_damage = damage;
	_m_lifeTimer = kLightningDuration;

	_playStrikeAnim(); // 目标身上播放雷电劈中序列帧动效(一次)
	_strike();     // 范围伤害并收集本轮额外目标
	_showRays();   // 按目标数量显示/补建/隐藏射线节点
	_updateRays(); // 定位一次射线(此后静止，0.2秒后隐藏)
}

// 范围伤害：以目标为中心，kChainRange范围内最近的kChainCount只同类型(怪物)
// 实体各受damage*kChainRatio伤害，不含目标本身(目标已承受原伤害)，
// 伤害不带攻击者(避免Buff连锁)；最近目标用于射线显示
void GameBuffLightning::_strike()
{
	if (!_m_target || !_m_target->getNode2D()) return;
	_m_rayTargets.clear();

	// 雷电只作用于怪物(同类型目标)：收集范围内怪物，按距离升序取最近N只
	float cx = _m_target->getNode2D()->getPosition().getX();
	float cy = _m_target->getNode2D()->getPosition().getY();
	size_t maxTargets = (size_t)GlobalConfig::buffValue(kBuffIdLightning,"target_count");
	float rangeSq = GlobalConfig::buffValue(kBuffIdLightning,"range") * GlobalConfig::buffValue(kBuffIdLightning,"range");
	int damage = (int)(_m_damage * GlobalConfig::buffValue(kBuffIdLightning,"damage_ratio"));
	if (damage < 1) damage = 1;

	std::vector<std::pair<float, GameMonster*>> candidates;
	for (GameMonster* monster : GameEntity::gameMonsters)
	{
		if (!monster || !monster->isAlive() || (GameActor*)monster == _m_target) continue;
		Boo::Node2D* n = monster->getNode2D();
		if (!n) continue;
		float dx = n->getPosition().getX() - cx;
		float dy = n->getPosition().getY() - cy;
		float distSq = dx * dx + dy * dy;
		if (distSq <= rangeSq) {
			candidates.push_back(std::make_pair(distSq, monster));
		}
	}
	std::sort(candidates.begin(), candidates.end(),
		[](const std::pair<float, GameMonster*>& a, const std::pair<float, GameMonster*>& b) {
			return a.first < b.first;
		});
	size_t count = candidates.size() < maxTargets ? candidates.size() : maxTargets;
	for (size_t i = 0; i < count; i++) {
		candidates[i].second->beAttack(damage);
		_m_rayTargets.push_back(candidates[i].second);
	}
}

// 播放目标身上的雷电劈中序列帧动效：一次性节点挂map的top节点下(不被其他怪物遮挡)，
// 触发时按怪物当前位置定位一次后不再跟随，尺寸=宿主实体短边(保正方形比例)，
// 非循环播放完最后一帧后自动销毁节点
void GameBuffLightning::_playStrikeAnim()
{
	if (!_m_target || !_m_target->getNode2D()) return;
	Boo::Node2D* topNode = GameEntity::gameMap ? GameEntity::gameMap->getTopNode() : nullptr;
	if (!topNode) return;
	Boo::Node2D* hostNode = _m_target->getNode2D();
	Boo::Node2D* animNode = new Boo::Node2D("StrikeAnim");
	// 播放时定位一次：ndRoot与ndTop仅z不同，x/y坐标可直接互用，此后不跟随怪物移动
	animNode->setPosition(hostNode->getPosition().getX(), hostNode->getPosition().getY(), 0.0f);
	float half = kLightningAnimScale * std::min(hostNode->getSize().getWidth(), hostNode->getSize().getHeight());
	animNode->setSize(half, half);
	animNode->setAnchor(0.5f, 0.5f);
	topNode->addChild(animNode);
	Boo::UISprite* animSprite = dynamic_cast<Boo::UISprite*>(animNode->addComponent("UISprite"));
	if (animSprite) {

	}
	UIFrameAnimation* anim = dynamic_cast<UIFrameAnimation*>(animNode->addComponent("BattleFrameAnimation"));
	if (!anim) {
		animNode->destroy();
		return;
	}
	std::vector<std::string> frames;
	for (int i = 0; i < kLightningAnimFrames; i++) {
		frames.push_back(SpriteResource::frameName(SpriteResource::frame(kLightningAnimRes, i)));
	}
	anim->play(kLightningAnimInterval, SpriteResource::atlas(kLightningAnimRes), frames, false);
}

// 按本轮目标数量处理射线节点池(复用规则)：
// 不够则补建(挂map的top节点下，挂UISprite显示射线贴图，初始隐藏)，
// 够则显示前N条、多余的隐藏。GameBuffLightning只负责管理，不作为父节点
void GameBuffLightning::_showRays()
{
	Boo::Node2D* topNode = GameEntity::gameMap ? GameEntity::gameMap->getTopNode() : nullptr;
	if (!topNode) return;
	size_t need = _m_rayTargets.size();

	while (_m_rays.size() < need) {
		Boo::Node2D* ray = new Boo::Node2D("Ray");
		ray->setAnchor(0.5f, 0.5f);   // 居中：节点位置=两端点中点，旋转绕中心
		ray->setPosition(0.0f, 0.0f, 0.0f);
		topNode->addChild(ray);
		Boo::UISprite* sprite = dynamic_cast<Boo::UISprite*>(ray->addComponent("UISprite"));
		if (sprite) {

			SpriteResource::apply(sprite, kLightningRayRes);
			sprite->setSizeMode(Boo::ESizeMode::Custom);
		}
		ray->setActive(false);
		_m_rays.push_back(ray);
	}

	for (size_t i = 0; i < _m_rays.size(); i++) {
		if (_m_rays[i]) {
			_m_rays[i]->setActive(i < need);
		}
	}
}

// 定位射线(触发时调用一次)：图片水平方向，节点置于两端点中点，
// 角度旋转到连线方向，高度不变(图原始高度)，宽度=两端点距离
void GameBuffLightning::_updateRays()
{
	if (!_m_target) return;
	Boo::Node2D* tn = _m_target->getNode2D();
	if (!tn) return;

	// 主目标中心(世界坐标)：实体原点即身体中心(body子节点anchor 0.5,0.5)
	float sx = tn->getPosition().getX();
	float sy = tn->getPosition().getY();

	size_t count = _m_rays.size() < _m_rayTargets.size() ? _m_rays.size() : _m_rayTargets.size();
	for (size_t i = 0; i < count; i++) {
		Boo::Node2D* ray = _m_rays[i];
		GameMonster* m = _m_rayTargets[i];
		if (!ray) continue;
		Boo::Node2D* mn = (m && m->isAlive()) ? m->getNode2D() : nullptr;
		if (!mn) {
			ray->setActive(false);
			continue;
		}
		// 额外目标中心(世界坐标)
		float ex = mn->getPosition().getX();
		float ey = mn->getPosition().getY();
		float dx = ex - sx;
		float dy = ey - sy;
		float len = std::sqrt(dx * dx + dy * dy);
		if (len < 1.0f) {
			ray->setActive(false);
			continue;
		}
		// 节点位置=两端点中点，宽度=距离，角度=连线方向(图片水平)
		ray->setPosition(sx + dx * 0.5f, sy + dy * 0.5f, 0.0f);
		ray->setSize(len, kLightningRayImgH);
		ray->setAngle(std::atan2(dy, dx) * (180.0f / 3.14159265358979323846f));
		ray->setActive(true);
	}
}

// 隐藏全部射线(计时归零时调用)
void GameBuffLightning::_hideAllRays()
{
	for (Boo::Node2D* ray : _m_rays) {
		if (ray) {
			ray->setActive(false);
		}
	}
}
