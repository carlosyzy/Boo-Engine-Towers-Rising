#include "ef-monster-hit.h"
#include "../game-mgr.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-particle.h"
#include "../../../global/global-config.h"

EfMonsterHit::EfMonsterHit(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_node(nullptr)
	, _m_particleNode(nullptr)
	, _m_particle(nullptr)
	, _m_playing(false)
	, _m_playTimer(0.0f)
	, _m_totalDuration(0.0f)
{
}

EfMonsterHit::~EfMonsterHit() {}

void EfMonsterHit::OnAwake()
{
	_m_node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!_m_node) return;

	// 粒子子节点：绑定UIParticle组件，粒子参数后续手动设置
	_m_particleNode = new Boo::Node2D("Particle");
	_m_particleNode->setPosition(0.0f, 0.0f, 0.0f);
	_m_particleNode->setAnchor(0.5f, 0.5f);
	_m_node->addChild(_m_particleNode);
	_m_particle = dynamic_cast<Boo::UIParticle*>(_m_particleNode->addComponent("BattleParticle"));
	if(_m_particle!=nullptr){
	Boo::Node2D* parent=dynamic_cast<Boo::Node2D*>(this->_m_node->getParent());
		_m_particle->setSpaceNode(parent);
		_m_particle->setAutoPlay(false);
		_m_particle->setIsLoop(false);
		_m_particle->setTexture("images/effect/ef-hit-drop.png");
	}
}

void EfMonsterHit::Update(float deltaTime)
{
	if (!GameMgr::applyBattleTime(deltaTime)) return;
	if (!_m_playing) return;

	// 播放计时：超过 粒子持续时间+生命周期 之和即播放完毕，置为可复用状态
	_m_playTimer += deltaTime;
	if (_m_playTimer >= _m_totalDuration) {
		_m_playing = false;
		if (_m_particle) {
			_m_particle->stop();
		}
	}
}

void EfMonsterHit::OnEnable() {}

void EfMonsterHit::LateUpdate(float deltaTime) {}

void EfMonsterHit::OnDisable() {}

void EfMonsterHit::OnDestroy()
{
	_m_node = nullptr;
	_m_particleNode = nullptr;
	_m_particle = nullptr;
	_m_playing = false;
}

// 播放受击特效：根据受击目标和攻击者属性设置粒子颜色，从粒子组件读取当前参数计算总时长
void EfMonsterHit::play(int buffId, bool monsterHit)
{
	if (!_m_particle) return;
	_m_particle->setDuration(0.1f);
	_m_particle->setTotalParticle(300);
	_m_particle->setEmissionRate(60);
	_m_particle->setLifeTime(0.2f, 0.3f);
	_m_particle->setStartSpeed(80.0f, 130.0f);
	_m_particle->setStartSize(10.0f, 20.0f);
	_m_particle->setEndSize(5.0f, 10.0f);

	// 怪物受击使用固定暗红色，其他目标按攻击者属性取色。
	float r = 0.1f, g = 0.1f, b = 0.1f;
	if (monsterHit) {
		r = 0.145f;
		g = 0.022f;
		b = 0.027f;
	} else {
		getAttrEffectColor(buffId, r, g, b);
	}
	_m_particle->setStartColor(Boo::Color(r, g, b, 1.0f), Boo::Color(r, g, b, 1.0f));
	_m_particle->setEndColor(Boo::Color(r, g, b, 0.9f), Boo::Color(r, g, b, 1.0f));
	_m_particle->setEmitterMode(Boo::EmitterMode::Divergent);
	_m_particle->setEmitterShape(Boo::EmitterShape::Point);

	// 总时长 = 粒子持续时间 + 生命周期(取最大值，保证尾部粒子消亡)
	_m_totalDuration = _m_particle->getDuration();
	float* lifeTime = _m_particle->getLifeTime();
	if (lifeTime) {
		_m_totalDuration += lifeTime[1];
	}

	_m_playing = true;
	_m_playTimer = 0.0f;
	_m_particle->play();
}
