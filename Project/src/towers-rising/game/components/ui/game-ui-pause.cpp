#include "game-ui-pause.h"
#include "../../../core/sprite-resource.h"
#include "../../../towers-rising.h"
#include "boo.h"

#include "core/components/ui/ui-button.h"
#include "core/components/ui/ui-input-event-intercept.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/scene/node-2d.h"
#include <utility>

namespace {
Boo::Node2D* makeNode(Boo::Node2D* parent, const char* name, float x, float y, float width, float height)
{
    auto* node = new Boo::Node2D(name);
    node->setPosition(x, y, 0);
    node->setSize(width, height);
    node->setAnchor(0.5f, 0.5f);
    parent->addChild(node);
    return node;
}

Boo::UISprite* makeSprite(Boo::Node2D* node, const std::string& path)
{
    auto* sprite = static_cast<Boo::UISprite*>(node->addComponent("UISprite"));
    sprite->setSizeMode(Boo::ESizeMode::Custom);
    SpriteResource::apply(sprite, path);
    return sprite;
}

void addLabel(Boo::Node2D* parent, float y, float width, int size, const char* label, const char* color)
{
    auto* node = makeNode(parent, "Label", 0, y, width, size);
    auto* text = static_cast<Boo::UIBMFontText*>(node->addComponent("UIBMFontText"));
    text->setBMFont("fonts/ink.fnt");
    text->setSize(size);
    text->setLineHeight(size);
    text->setColor(color);
    text->setText(label);
}

Boo::UIButton* makeButton(Boo::Node2D* panel, const char* name, float x, const char* path,
                         const char* label, const char* color)
{
    auto* node = makeNode(panel, name, x, -79, 218, 70);
    makeSprite(node, path);
    addLabel(node, 0, 200, 32, label, color);
    return static_cast<Boo::UIButton*>(node->addComponent("BattleButton"));
}
}

GameUIPause::GameUIPause(std::string name, Boo::Node* node, std::string uuid)
    : Boo::Component(name, node, uuid)
{
    _layer = Boo::EComponentLayer::Layer2D;
}

void GameUIPause::setOnResume(std::function<void()> callback)
{
    _onResume = std::move(callback);
}

void GameUIPause::OnAwake()
{
    auto* root = static_cast<Boo::Node2D*>(getNode());
    auto* mask = makeNode(root, "Mask", 0, 0, 4096, 4096);
    auto* dimmer = makeSprite(mask, Boo::AssetBuiltinTexture::Default);
    dimmer->setColor(0.08f, 0.09f, 0.07f, 0.95f);
    mask->addComponent("UIInputEventIntercept");

    auto* panel = makeNode(root, "Panel", 0, 0, 580, 338);
    makeSprite(panel, "images/game/panel.png");
    makeSprite(makeNode(panel, "PauseBadge", 0, 101, 78, 78), "images/game/game-atlas.atlas#badge.png");
    addLabel(panel, 33, 500, 46, "游戏已经暂停", "#3A3023");

    auto* resume = makeButton(panel, "Resume", -122, "images/game/game-atlas.atlas#resume.png", "恢复游戏", "#FFF4DA");
    resume->setOnClickListener([this](Boo::FNodeTouchEvent&) {
        if (_closing) return;
        _closing = true;
        Boo::audioManager->playSound("audios/button.mp3");
        if (_onResume) _onResume();
        getNode()->destroy();
    });

    auto* exit = makeButton(panel, "Exit", 122, "images/game/game-atlas.atlas#exit.png", "退出游戏", "#493B2A");
    exit->setOnClickListener([this](Boo::FNodeTouchEvent&) {
        auto* app = TowersRising::getInstance();
        if (_closing || !app) return;
        _closing = true;
        Boo::audioManager->playSound("audios/button.mp3");
        app->openHomeScene();
    });
}
