#include "home-3d.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-3d.h"
#include "core/renderer/camera.h"

Home3D::Home3D(std::string name, Boo::Node* node, std::string uuid)
    : Boo::Component(name, node, uuid) {}

Home3D::~Home3D() {}

void Home3D::OnAwake()
{
    createCamera3D();
}

void Home3D::OnEnable() {}

void Home3D::Update(float deltaTime) {}

void Home3D::LateUpdate(float deltaTime) {}

void Home3D::OnDisable() {}

void Home3D::OnDestroy()
{
}

void Home3D::createCamera3D()
{
    Boo::Node3D* node = dynamic_cast<Boo::Node3D*>(getNode());
    if (!node) return;

    Boo::Node3D* cameraNode = new Boo::Node3D("Camera3D");
    cameraNode->setPosition(0.0f, 5.0f, 10.0f);
    cameraNode->setEulerAngles(-20.0f, 0.0f, 0.0f);
    node->addChild(cameraNode);

    Boo::Camera* camera = dynamic_cast<Boo::Camera*>(cameraNode->addComponent("Camera"));
    if (camera) {
        camera->addGroupID(Boo::ENodeGroup::Node3D);
        camera->setProjection(Boo::ECameraProjection::Perspective);
        camera->setPriority(0);
    }
}
