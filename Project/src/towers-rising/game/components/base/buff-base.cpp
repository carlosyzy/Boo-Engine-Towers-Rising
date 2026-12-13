#include "buff-base.h"
#include "boo.h"
#include "core/scene/node-2d.h"

BuffBase::BuffBase(std::string name, Boo::Node* node, std::string uuid)
	: GameObject(name, node, uuid)
	, _m_node(nullptr)
{
	_layer = Boo::EComponentLayer::Layer2D;
}

BuffBase::~BuffBase() {}

void BuffBase::OnAwake()
{
	_m_node = dynamic_cast<Boo::Node2D*>(getNode());
}

void BuffBase::OnEnable() {}

void BuffBase::Update(float deltaTime) {}

void BuffBase::LateUpdate(float deltaTime) {}

void BuffBase::OnDisable() {}

void BuffBase::OnDestroy()
{
	_m_node = nullptr;
}
