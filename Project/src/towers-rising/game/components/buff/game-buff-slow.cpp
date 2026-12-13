#include "../../../global/global-config.h"
#include "../game-mgr.h"
#include "../../game-entity.h"
#include "../../../core/sprite-resource.h"
#include "game-buff-slow.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "../base/game-actor.h"

namespace {
bool isFlyingMonster(const GameActor* target)
{
    const auto* config = GlobalConfig::getMonsterConfig(target->getId());
    return config && config->type == 2;
}
}

GameBuffSlow::GameBuffSlow(std::string name, Boo::Node *node, std::string uuid)
	: BuffBase(name, node, uuid)
	, _m_target(nullptr)
	, _m_remaining(0.0f)
	, _m_effectNode(nullptr)
{
}

GameBuffSlow::~GameBuffSlow() {}

void GameBuffSlow::Update(float deltaTime)
{
    if (!GameMgr::applyBattleTime(deltaTime)) return;
    if (_m_remaining <= 0.0f || !_m_target) return;
    if (!_m_target->isAlive()) {
        _release();
        return;
    }
    if (!GameEntity::canSimulateCombat()) return;
    if (deltaTime >= _m_remaining) {
        _release();
        return;
    }
    _m_remaining -= deltaTime;
}

void GameBuffSlow::OnDestroy()
{
    _release();
    _m_target = nullptr;
}

void GameBuffSlow::init(GameActor* target)
{
    _m_target = target;
}

void GameBuffSlow::trigger()
{
    if (!_m_target) return;
    if (_m_remaining <= 0.0f) {
        _m_target->freeze();
        _playEffect();
    }
    _m_remaining = 0.5f;
}

void GameBuffSlow::_release()
{
    if (_m_remaining > 0.0f && _m_target) _m_target->unfreeze();
    _m_remaining = 0.0f;
    _stopEffect();
}

void GameBuffSlow::_playEffect()
{
    auto* targetNode = _m_target ? _m_target->getNode2D() : nullptr;
    if (!targetNode) return;

    _m_effectNode = new Boo::Node2D("SlowEffect");
    _m_effectNode->setAnchor(0.5f, 0.5f);
    targetNode->addChild(_m_effectNode);
    if (auto* sprite = dynamic_cast<Boo::UISprite*>(_m_effectNode->addComponent("UISprite"))) {
        sprite->setSizeMode(Boo::ESizeMode::Custom);
        const char* frame = isFlyingMonster(_m_target)
            ? "enemy-buff-root-air.png" : "enemy-buff-root.png";
        SpriteResource::apply(sprite, std::string("images/effect/ef-buff-3001/ef-buff-3001-atlas.atlas#") + frame);
    }
	const auto size = targetNode->getSize();
	if (isFlyingMonster(_m_target)) {
		constexpr float airEffectScale = 0.75f;
		_m_effectNode->setSize(size.getWidth() * 1.55f * airEffectScale,
		                      size.getHeight() * 0.85f * airEffectScale);
		_m_effectNode->setPosition(0.0f, -size.getHeight() * 0.18f, 0.0f);
		return;
	}
	const float width = size.getWidth() * 1.2f * 1.5f;
	const float baseHeight = width * 0.46f;
	const float height = baseHeight * 1.25f;
	_m_effectNode->setSize(width, height);
	const float centerY = -size.getHeight() * 0.36f;
	_m_effectNode->setPosition(0.0f, centerY + (height - baseHeight) * 0.5f, 0.0f);
}

void GameBuffSlow::_stopEffect()
{
	if (_m_effectNode) {
		_m_effectNode->destroy();
		_m_effectNode = nullptr;
	}
}
