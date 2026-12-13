#include "../../../global/global-config.h"
#include "../game-mgr.h"
#include "../../game-entity.h"
#include "../../../core/sprite-resource.h"
#include "game-buff-burn.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "../../../core/components/ui-frame-animation.h"
#include "../base/game-actor.h"

// 灼烧参数(数值来自 XLSX Buff 表)：每0.5秒造成目标基础生命值10%的伤害，共3次

// 灼烧效果序列帧资源(images/effect/ef-buff-3000，9帧，原图86x105)
static const char* kBurnEffectRes = "images/effect/ef-buff-3000/ef-buff-3000-atlas.atlas#";
static const int kBurnEffectFrames = 9;
static const float kBurnEffectImgW = 86.0f;
static const float kBurnEffectImgH = 105.0f;

GameBuffBurn::GameBuffBurn(std::string name, Boo::Node *node, std::string uuid)
	: BuffBase(name, node, uuid)
	, _m_target(nullptr)
	, _m_timer(0.0f)
	, _m_remainHits(0)
	, _m_effectNode(nullptr)
	, _m_effectAnim(nullptr)
{
}

GameBuffBurn::~GameBuffBurn() {}

// 灼烧：剩余次数>0时每隔kBurnInterval秒造成目标基础生命值kBurnRatio比例伤害，次数用完停止(常驻不销毁)
void GameBuffBurn::Update(float deltaTime)
{
    if (!GameMgr::applyBattleTime(deltaTime)) return;
    if(!GameEntity::canSimulateCombat()) return;
	if (!_m_target || _m_remainHits <= 0) return;

	// 目标死亡：停止灼烧(常驻组件不销毁)
	if (!_m_target->isAlive()) {
		_m_remainHits = 0;
		_stopEffect();
		return;
	}

	_m_timer += deltaTime;
	if (_m_timer >= GlobalConfig::buffValue(kBuffIdBurn,"interval"))
	{
		_m_timer -= GlobalConfig::buffValue(kBuffIdBurn,"interval");
		int damage = (int)(_m_target->getInitMaxHp() * GlobalConfig::buffValue(kBuffIdBurn,"damage_ratio"));
		if (damage < 1) damage = 1;
		_m_target->beAttack(damage);
		_m_remainHits--;
		// 次数用完：灼烧结束，停止效果播放
		if (_m_remainHits <= 0) {
			_stopEffect();
		}
	}
}

void GameBuffBurn::OnDestroy()
{
	_m_target = nullptr;
	_m_effectNode = nullptr;
	_m_effectAnim = nullptr;
}

// 初始化：记录目标(常驻组件，创建实体时挂载)
void GameBuffBurn::init(GameActor *target)
{
	_m_target = target;
	_m_timer = 0.0f;
	_m_remainHits = 0;
}

// 触发灼烧：重置剩余次数为kBurnCount次
// - 灼烧中：不重置间隔计时(连续攻击不清CD)，仅重置次数
// - 未灼烧：间隔计时从0开始(第一次伤害在间隔后，非挂载即触发)，开始播放效果
void GameBuffBurn::trigger()
{
	if (_m_remainHits <= 0) {
		_m_timer = 0.0f;
		_playEffect();
	}
	_m_remainHits = GlobalConfig::buffValue(kBuffIdBurn,"ticks");
}

// 创建/复用效果子节点并循环播放灼烧序列帧动画
void GameBuffBurn::_playEffect()
{
	auto* targetNode = _m_target ? _m_target->getNode2D() : nullptr;
	if (!targetNode) return;
	// 首次触发：创建效果子节点(UISprite用Custom模式按节点尺寸显示)
	if (!_m_effectNode) {
		_m_effectNode = new Boo::Node2D("BurnEffect");
		_m_effectNode->setPosition(0.0f, 0.0f, 0.0f);
		_m_effectNode->setAnchor(0.5f, 0.5f);
		targetNode->addChild(_m_effectNode);
		// 尺寸：高度与buff节点(宿主实体)一致，宽度按原图86x105等比缩放
		float h = targetNode->getSize().getHeight();
		float w = kBurnEffectImgW * h / kBurnEffectImgH;
		_m_effectNode->setSize(w, h);
		Boo::UISprite* sprite = dynamic_cast<Boo::UISprite*>(_m_effectNode->addComponent("UISprite"));
		if (sprite) {

			sprite->setSizeMode(Boo::ESizeMode::Custom);
		}
		_m_effectAnim = dynamic_cast<UIFrameAnimation*>(_m_effectNode->addComponent("BattleFrameAnimation"));
	}
	if (_m_effectAnim) {
		// 帧间隔固定0.1秒
		float interval = 0.1f;
		std::vector<std::string> frames;
		for (int i = 0; i < kBurnEffectFrames; i++) {
			frames.push_back(SpriteResource::frameName(SpriteResource::frame(kBurnEffectRes, i)));
		}
		_m_effectAnim->play(interval, SpriteResource::atlas(kBurnEffectRes), frames, true);
	}
}

// 停止效果播放并销毁效果子节点
void GameBuffBurn::_stopEffect()
{
	_m_effectAnim = nullptr;
	if (_m_effectNode) {
		_m_effectNode->destroy();
		_m_effectNode = nullptr;
	}
}
