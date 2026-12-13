#include "skill-base.h"
#include "boo.h"
#include "core/scene/node-2d.h"

SkillBase::SkillBase(std::string name, Boo::Node* node, std::string uuid)
	: GameObject(name, node, uuid)
	, _m_node(nullptr)
{
	_layer = Boo::EComponentLayer::Layer2D;
}

SkillBase::~SkillBase() {}

void SkillBase::OnAwake()
{
	_m_node = dynamic_cast<Boo::Node2D*>(getNode());
}
