#include "../../../core/sprite-resource.h"
#include "effect-upgrade-hint.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "log.h"

EffectUpgradeHint::EffectUpgradeHint(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_ndSprite(nullptr)
	, _m_curY(0.0f)
	, _m_dir(1.0f)
	, _m_speedUp(60.0f)
	, _m_speedDown(30.0f)
	, _m_range(10.0f)
{
	_layer = Boo::EComponentLayer::Layer2D;
}

EffectUpgradeHint::~EffectUpgradeHint() {}

void EffectUpgradeHint::OnAwake()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(_node);
	if (!node) return;

	// 创建子节点并添加UISprite
	_m_ndSprite = new Boo::Node2D("ndSprite");
	node->addChild(_m_ndSprite);
	_m_ndSprite->setSize(node->getSize().getWidth(), node->getSize().getHeight());
	_m_ndSprite->setAnchor(0.5f, 0.5f);
	_m_ndSprite->setPosition(0.0f, 0.0f, 0.0f);

	Boo::UISprite* sprite = dynamic_cast<Boo::UISprite*>(_m_ndSprite->addComponent("UISprite"));
	if (sprite) {
		// sprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(sprite, "images/home/home-atlas.atlas#Upgrade.png", true);
	}
}

void EffectUpgradeHint::OnEnable()
{
	// 复位到中心，从0开始向上移动
	_m_curY = 0.0f;
	_m_dir = 1.0f;
	if (_m_ndSprite) {
		_m_ndSprite->setPosition(0.0f, 0.0f, 0.0f);
	}
}

void EffectUpgradeHint::Update(float deltaTime)
{
	if (!_m_ndSprite) return;

	// 上移快，下移慢
	float speed = (_m_dir > 0.0f) ? _m_speedUp : _m_speedDown;
	_m_curY += _m_dir * speed * deltaTime;
	if (_m_curY >= _m_range) {
		_m_curY = _m_range;
		_m_dir = -1.0f;
	}
	else if (_m_curY <= -_m_range) {
		_m_curY = -_m_range;
		_m_dir = 1.0f;
	}
	_m_ndSprite->setPosition(0.0f, _m_curY, 0.0f);
}

void EffectUpgradeHint::LateUpdate(float deltaTime) {}

void EffectUpgradeHint::OnDisable()
{
	// 禁用时Update不再执行，移动自动停止
}

void EffectUpgradeHint::OnDestroy() {}
