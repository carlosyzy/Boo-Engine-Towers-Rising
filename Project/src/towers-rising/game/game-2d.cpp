#include "game-2d.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/camera.h"
#include "components/game-map.h"
#include "components/game-ui.h"
#include "core/audio/audio-manager.h"
#include "core/audio/audio-music.h"
#include "components/game-load.h"
#include "components/game-mgr.h"
#include "game-entity.h"

Game2D::Game2D(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, m_node(nullptr)
    , _bgAssetLoadId(-1)
    , _bgAudio(nullptr)
{
}

Game2D::~Game2D() {}

void Game2D::OnAwake()
{
	m_node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!m_node) return;

	this->createCamera2D();
	this->createMapNode();
	this->createUINode();
	m_node->addComponent("GameMgr");
	this->createLoadNode();
}

void Game2D::OnEnable() {}

void Game2D::Update(float deltaTime) {}

void Game2D::LateUpdate(float deltaTime) {}

void Game2D::OnDisable() {}

void Game2D::OnDestroy()
{
	// 场景销毁：重置对局状态(注意：结算结果与奖励保留，供home界面结算)
	GameEntity::resetGame();
	this->removeBgAudio();
}

void Game2D::createCamera2D()
{
	Boo::Node2D* cameraNode = new Boo::Node2D("Camera2D");
	cameraNode->setPosition(0.0f, 0.0f, 0.0f);
	m_node->addChild(cameraNode);

	Boo::Camera* camera = dynamic_cast<Boo::Camera*>(cameraNode->addComponent("Camera"));
	if (camera) {
		camera->addGroupID(Boo::ENodeGroup::Node2D);
		camera->setProjection(Boo::ECameraProjection::Ortho);
		camera->setPriority(100);
	}
}

// 地图节点：底层，固定尺寸2000x2000，通过偏移跟随玩家
void Game2D::createMapNode()
{
	Boo::Node2D* ndMap = new Boo::Node2D("map");
	ndMap->setPosition(0.0f, 0.0f, 0.0f);
	ndMap->setSize(2000.0f, 2000.0f);
	ndMap->setAnchor(0.5f, 0.5f);
	m_node->addChild(ndMap);
	ndMap->addComponent("GameMap");
}

// 玩家节点由 GameMap 创建(作为地图子节点)，见 game-map.cpp 的 _createPlayerNode

// UI节点：最上层，设计分辨率720x1280
void Game2D::createUINode()
{
	Boo::Node2D* ndUI = new Boo::Node2D("ui");
	ndUI->setPosition(0.0f, 0.0f, 2.0f);
	ndUI->setSize(720.0f, 1280.0f);
	ndUI->setAnchor(0.5f, 0.5f);
	m_node->addChild(ndUI);
	ndUI->addComponent("GameUI");
}
void Game2D::createLoadNode()
{
    auto* load = new Boo::Node2D("load");
    load->setSize(720.0f, 1600.0f);
    load->setAnchor(0.5f, 0.5f);
    m_node->addChild(load);
    load->addComponent("GameLoad");
}

void Game2D::initBgAudio()
{
    this->_bgAssetLoadId = Boo::assetManager->asyncLoadAsset("audios/bg-game.mp3",[this](Boo::Asset* asset)
    {
        this->_bgAudio = Boo::audioManager->playMusic("audios/bg-game.mp3", true);
    });
}
void Game2D::removeBgAudio()
{
    Boo::assetManager->removeAsyncLoadCall(this->_bgAssetLoadId);
    if(this->_bgAudio!=nullptr){
        this->_bgAudio->stop();
        this->_bgAudio->destroy();
    }
}
