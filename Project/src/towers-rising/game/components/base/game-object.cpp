#include "game-object.h"

GameObject::GameObject(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
{
}

GameObject::~GameObject() {}
