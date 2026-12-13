#include "../global/text-colors.h"
#include "home-2d.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/camera.h"
#include "core/audio/audio-manager.h"
#include "core/audio/audio-music.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/asset/material-asset.h"
#include "core/components/ui/ui-list-view/ui-list-view.h"
#include "core/components/ui/ui-list-view/ui-list-view-item.h"



Home2D::Home2D(std::string name, Boo::Node* node, std::string uuid)
    : Boo::Component(name, node, uuid)
    , _bgAssetLoadId(-1)
    , _preloadAssetLoadId(-1)
    , _m_debugItemSeq(0)
    , _bgAudio(nullptr) {}

Home2D::~Home2D() {}

void Home2D::OnAwake()
{
    createCamera2D();
    createMapNode();
    createUINode();
    initBgAudio();
    // // 界面初始化完毕后预加载对局必须资源(云开屏图等未预载会致首次进入黑屏)
     // Boo::Node2D* uiNode = new Boo::Node2D("text-atlas-frame");
    // uiNode->setPosition(-2.0f, 0.0f, 0.0f);
    // uiNode->setSize(300.0f, 300.0f);  // layout.json: width=726, height=1286
    // this->_node->addChild(uiNode);
    // Boo::UISprite* uiSprite = dynamic_cast<Boo::UISprite*>(uiNode->addComponent("UISprite"));
    // uiSprite->setMaterial("shader/ui.mtl");
    // Boo::MaterialAsset* material = uiSprite->getMaterial();
    // uiSprite->setAtlasFrame("images/home/home-atlas.atlas","BtnUpgrade.png");
    // LOGI("Home2D::OnAwake() material:uuid: %s rendererState: %s", material->getUuid().c_str(), material->getGfxMaterial()->getRendererState().generateKey().c_str());
    
}

void Home2D::OnEnable() {}

void Home2D::Update(float deltaTime) {}

void Home2D::LateUpdate(float deltaTime) {}

void Home2D::OnDisable() {}

void Home2D::OnDestroy()
{
    this->removeBgAudio();
    Boo::assetManager->removeAsyncLoadCall(this->_preloadAssetLoadId);
}

void Home2D::createCamera2D()
{
    Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
    if (!node) return;

    Boo::Node2D* cameraNode = new Boo::Node2D("Camera2D");
    cameraNode->setPosition(0.0f, 0.0f, 0.0f);
    node->addChild(cameraNode);

    Boo::Camera* camera = dynamic_cast<Boo::Camera*>(cameraNode->addComponent("Camera"));
    if (camera) {
        camera->addGroupID(Boo::ENodeGroup::Node2D);
        camera->setProjection(Boo::ECameraProjection::Ortho);
        camera->setPriority(100);
    }
}

void Home2D::createMapNode()
{
    Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
    if (!node) return;

    // ndMap - 底层地图节点，固定尺寸 2000x2000
    Boo::Node2D* ndMap = new Boo::Node2D("ndMap");
    ndMap->setPosition(0.0f, 0.0f, 0.0f);
    ndMap->setSize(2000.0f, 2000.0f);
    ndMap->setAnchor(0.5f, 0.5f);
    node->addChild(ndMap);
    ndMap->addComponent("HomeMap");
}

void Home2D::createUINode()
{
    Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
    if (!node) return;

    // ndUI - 顶部UI节点，设计分辨率 720x1280
    Boo::Node2D* ndUI = new Boo::Node2D("ndUI");
    ndUI->setPosition(0.0f, 0.0f, 1.0f);
    ndUI->setSize(720.0f, 1280.0f);
    ndUI->setAnchor(0.5f, 0.5f);
    node->addChild(ndUI);
    ndUI->addComponent("HomeUI");
}

// 主页调试列表：创建DebugListView节点绑定UIListView组件(垂直布局)，
// 设置item创建工厂/激活与失活回调，用于调试列表组件
void Home2D::createDebugListView()
{
    Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
    if (!node) return;

    // 根节点：屏幕居中偏下，半透明黑底便于观察列表区域
    Boo::Node2D* listViewNode = new Boo::Node2D("DebugListView");
    listViewNode->setPosition(0.0f, 0.0f, 5.0f);
    listViewNode->setSize(320.0f, 400.0f);
    listViewNode->setAnchor(0.5f, 0.5f);
    node->addChild(listViewNode);
    Boo::UISprite* bgSprite = dynamic_cast<Boo::UISprite*>(listViewNode->addComponent("UISprite"));
    if (bgSprite) {
        // bgSprite->setMaterial("shader/ui.mtl");
        bgSprite->setTexture(Boo::AssetBuiltinTexture::Default);
        bgSprite->setColor(0.0f, 0.0f, 1.0f, 1.5f);
    }

    // 绑定UIListView组件
    Boo::UIListView* listView = dynamic_cast<Boo::UIListView*>(listViewNode->addComponent("UIListView"));
    if (!listView) {
        LOGE("[TowersRising:Home2D]::create UIListView component failed");
        return;
    }
    listView->initListView(20, 0);
    // item创建工厂：280x60白色半透明色块 + 序号文本
    listView->onCreateItemCallback([this]() -> Boo::Node2D* {
        Boo::Node2D* item = new Boo::Node2D("item");
        item->setPosition(0.0f, 0.0f, 0.0f);
        item->setSize(280.0f, 60.0f);
        item->setAnchor(0.5f, 0.5f);

        Boo::UISprite* itemSprite = dynamic_cast<Boo::UISprite*>(item->addComponent("UISprite"));
        if (itemSprite) {
            // itemSprite->setMaterial("shader/ui.mtl");
            itemSprite->setTexture(Boo::AssetBuiltinTexture::Default);
            itemSprite->setColor(1.0f, 1.0f, 1.0f, 0.6f);
        }

        Boo::Node2D* textNode = new Boo::Node2D("Text");
        textNode->setPosition(0.0f, 0.0f, 0.0f);
        textNode->setSize(140.0f, 36.0f);
        textNode->setAnchor(0.5f, 0.5f);
        item->addChild(textNode);
        Boo::UIBMFontText* text = dynamic_cast<Boo::UIBMFontText*>(textNode->addComponent("UIBMFontText"));
        if (text) {
            // text->setMaterial("shader/ui.mtl");
            text->setBMFont("fonts/ink.fnt");
            text->setSize(36);
            text->setLineHeight(36);
            text->setColor(TextColors::Normal);
            text->setText("item " + std::to_string(_m_debugItemSeq++));
        }
        return item;
    });

    // 初始化列表：数据20条，起始索引0(实际创建数量受content高度限制)
    listView->initListView(20, 0);
}

void Home2D::initBgAudio()
{
    this->_bgAssetLoadId = Boo::assetManager->asyncLoadAsset("audios/bg-home.mp3",[this](Boo::Asset* asset)
    {
        this->_bgAudio = Boo::audioManager->playMusic("audios/bg-home.mp3", true);
        if (!this->_bgAudio) {
            LOGW("[TowersRising:Home2D]::Home music unavailable (audios/bg-home.mp3)");
        }
    });
}
void Home2D::removeBgAudio()
{
    Boo::assetManager->removeAsyncLoadCall(this->_bgAssetLoadId);
    if(this->_bgAudio!=nullptr){
        this->_bgAudio->stop();
        this->_bgAudio->destroy();
    }
}

// 仅预热局内加载页背景；实际战斗资源由GameLoad在开局前加载。
void Home2D::preloadGameResources()
{
    std::vector<std::string> paths = {
        "images/game/loadBg.png",
    };
    this->_preloadAssetLoadId = Boo::assetManager->asyncLoadAssets(paths,
        [](std::vector<Boo::Asset*> assets) {
            LOGI("[TowersRising:Home2D]::battle resources preloaded (%d)", (int)assets.size());
        });
}
