#include "../../../global/text-colors.h"
#include "../game-mgr.h"
#include "../../../core/sprite-resource.h"
#include "ef-exp-ball.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/renderer/ui/ui-trail.h"
#include "core/asset/texture-asset.h"
#include "../player/game-player.h"
#include "../../game-entity.h"
#include "../game-map.h"
#include "../../../global/global-config.h"
#include "../../../global/global-data.h"
#include <cmath>
#include <cstdlib>

// 在30像素高度基础上再放大1.1倍，后再放大1/5(×1.2)，宽度根据纹理原始宽高比计算。
static const float kBallDisplayHeight = 20.0f * 1.5f * 1.1f * 1.2f;
// 弹出阶段重力(像素/秒²，向下)：初速与重力同比放大(时间缩短1/3，弹跳高度与散落幅度不变)
static const float kGravity = -2025.0f;
// 弹出初速范围(像素/秒)：水平60~135随机方向，垂直420~540向上
static const float kEjectVelXMin = 60.0f;
static const float kEjectVelXMax = 135.0f;
static const float kEjectVelYMin = 420.0f;
static const float kEjectVelYMax = 540.0f;
// 飞行速度(像素/秒，飞行时长=距离/速度，钳制0.3~1.0秒)
static const float kFlySpeed = 900.0f;

// [0,1)随机数
static float _ballRand01()
{
	return (float)std::rand() / (float)RAND_MAX;
}

EfExpBall::EfExpBall(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_state(State::Eject)
	, _m_node(nullptr)
	, _m_trail(nullptr)
	, _m_posX(0.0f)
	, _m_posY(0.0f)
	, _m_velX(0.0f)
	, _m_velY(0.0f)
	, _m_startY(0.0f)
	, _m_flyStartX(0.0f)
	, _m_flyStartY(0.0f)
	, _m_flyTimer(0.0f)
	, _m_flyDuration(1.0f)
{
}

EfExpBall::~EfExpBall() {}

void EfExpBall::OnAwake()
{
	_m_node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!_m_node) return;

	// 显示：使用全局映射的新经验图标，保持自定义显示尺寸。
	_m_node->setSize(kBallDisplayHeight, kBallDisplayHeight);
	Boo::UISprite* sprite = dynamic_cast<Boo::UISprite*>(_m_node->addComponent("UISprite"));
	if (sprite) {
		sprite->setSizeMode(Boo::ESizeMode::Custom);
		// sprite->setMaterial("shader/ui.mtl");
		const auto* exp = GlobalConfig::getBaseRewardConfig(static_cast<int>(EBaseRewardId::Exp));
		const std::string texturePath = exp ? exp->icon : "images/icons/icons-atlas.atlas#icon-exp.png";
		SpriteResource::apply(sprite, texturePath);
		const auto size = SpriteResource::originalSize(texturePath);
		if (size.first > 0 && size.second > 0) {
			const float aspectRatio = static_cast<float>(size.first) / size.second;
			_m_node->setSize(kBallDisplayHeight * aspectRatio, kBallDisplayHeight);
		}
	}
	_m_node->setAnchor(0.5f, 0.5f);

	// 仅在飞向玩家时播放，弹出和落地阶段不记录轨迹。
	auto* trailNode = new Boo::Node2D("Trail");
	_m_node->addChild(trailNode);
	_m_trail = dynamic_cast<Boo::UITrail*>(trailNode->addComponent("BattleTrail"));
	if (_m_trail) {
		_m_trail->setWidth(26);
		_m_trail->setLifeTime(0.2f);
		_m_trail->setTexture("images/game/trail-white.png");
		_m_trail->setColor(0.035f, 0.16f, 0.13f, 0.45f);
	}
}

void EfExpBall::OnEnable() {}

void EfExpBall::Update(float deltaTime)
{
	if (!GameMgr::applyBattleTime(deltaTime)) return;
	if (!_m_node) return;

	if (_m_state == State::Eject) {
		// 抛物线弹出：位置积分 + 重力
		_m_posX += _m_velX * deltaTime;
		_m_posY += _m_velY * deltaTime;
		_m_velY += kGravity * deltaTime;
		_m_node->setPosition(_m_posX, _m_posY, 0.0f);

		// 下落中落回出生高度 → 落地静止(落点已偏移出生点偏左/偏右)
		if (_m_velY < 0.0f && _m_posY <= _m_startY) {
			_m_posY = _m_startY;
			_m_node->setPosition(_m_posX, _m_posY, 0.0f);
			_m_state = State::Idle;
			if (_m_trail) _m_trail->stop();
		}
	} else if (_m_state == State::Fly) {
		// 飞向玩家：每帧取玩家当前位置插值(玩家移动时自然追踪)
		GamePlayer* player = GameEntity::gamePlayer;
		if (!player) {
			_destroy();
			return;
		}
		_m_flyTimer += deltaTime;
		float u = _m_flyTimer / _m_flyDuration;
		if (u >= 1.0f) {
            if (!_m_rewardCollected && _m_reward.id > 0 && _m_reward.num > 0) {
                _m_rewardCollected = true;
                if(GameEntity::gameMgr) GameEntity::gameMgr->collectPickupReward(_m_rewardToken);
            }
			_destroy();
			return;
		}
		float tx = player->getPosX();
		float ty = player->getPosY();
		_m_posX = _m_flyStartX + (tx - _m_flyStartX) * u;
		_m_posY = _m_flyStartY + (ty - _m_flyStartY) * u;
		_m_node->setPosition(_m_posX, _m_posY, 0.0f);
	}
	// Idle：落地静止，等待统一收取
}

void EfExpBall::LateUpdate(float deltaTime) {}

void EfExpBall::OnDisable() {}

void EfExpBall::OnDestroy()
{
	// 从GameMap经验球列表移除
	if (GameEntity::gameMap) {
		GameEntity::gameMap->removeExpBall(this);
	}
	_m_node = nullptr;
	_m_trail = nullptr;
}

void EfExpBall::setReward(const RewardItem& reward)
{
    if (!_m_node || _m_reward.id > 0 || reward.num <= 0) return;
    const auto* config = GlobalConfig::getBaseRewardConfig(reward.id);
    if (!config) return;
    if(!GameEntity::gameMgr) return;
    _m_rewardToken=GameEntity::gameMgr->registerPickupReward(reward);
    if(!_m_rewardToken) return;
    _m_reward = reward;
    auto* sprite = dynamic_cast<Boo::UISprite*>(_m_node->getComponent("UISprite"));
    if (sprite) SpriteResource::apply(sprite, config->icon);
    const auto size = SpriteResource::originalSize(config->icon);
    const float height = 54.0f;
    const float width = size.second > 0 ? height * size.first / size.second : height;
    _m_node->setSize(width, height);

    auto* quantity = new Boo::Node2D("RewardQuantity");
    quantity->setPosition(width * 0.5f, -height * 0.5f, 0);
    quantity->setAnchor(1.0f, 0.0f); // bottom-right, follows the ball throughout its flight
    _m_node->addChild(quantity);
    auto* text = dynamic_cast<Boo::UIBMFontText*>(quantity->addComponent("UIBMFontText"));
    if (text) {
        text->setBMFont("fonts/ink.fnt");
        text->setSize(22);
        text->setLineHeight(22);
        text->setColor(TextColors::Normal);
        text->setText("x" + std::to_string(reward.num));
    }
}

// 初始化：记录出生位置并随机弹出参数(水平随机方向/力度，落点偏左或偏右)
void EfExpBall::init(float x, float y)
{
	_m_posX = x;
	_m_posY = y;
	_m_startY = y;
	_m_state = State::Eject;

	// 随机弹出：水平向左/向右随机(40~90)，垂直向上(280~360)
	float side = (_ballRand01() < 0.5f ? -1.0f : 1.0f);
	_m_velX = side * (kEjectVelXMin + _ballRand01() * (kEjectVelXMax - kEjectVelXMin));
	_m_velY = kEjectVelYMin + _ballRand01() * (kEjectVelYMax - kEjectVelYMin);

	if (_m_node) {
		_m_node->setPosition(x, y, 0.0f);
	}
	// 掉落弹出阶段不播放拖尾，只有飞向玩家时才播放
}

// 开始飞向玩家：记录起点，飞行时长按距离自适应(0.3~1.0秒，保证1秒内到达)
void EfExpBall::flyToPlayer()
{
	if (_m_state == State::Fly || !_m_node) return;

	GamePlayer* player = GameEntity::gamePlayer;
	if (!player) {
		_destroy();
		return;
	}

	_m_state = State::Fly;
	_m_flyStartX = _m_posX;
	_m_flyStartY = _m_posY;
	_m_flyTimer = 0.0f;

	if (_m_trail) {
		_m_trail->play();
	}

	float dx = player->getPosX() - _m_posX;
	float dy = player->getPosY() - _m_posY;
	float dist = std::sqrt(dx * dx + dy * dy);
	_m_flyDuration = dist / kFlySpeed;
	if (_m_flyDuration < 0.3f) _m_flyDuration = 0.3f;
	if (_m_flyDuration > 1.0f) _m_flyDuration = 1.0f;
}

// 销毁节点(带防重复)
void EfExpBall::_destroy()
{
	if (!_m_node) return;
	Boo::Node* node = _m_node;
	_m_node = nullptr;
	node->destroy(); // 触发OnDestroy(从GameMap列表移除)
}
