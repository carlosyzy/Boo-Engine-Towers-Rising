#include "../../global/text-colors.h"
#include "load-ui.h"
#include "boo.h"
#include "core/asset/asset-manager.h"
#include "core/asset/atlas-asset.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr auto kLogoAtlasPath = "images/load/title-logo.atlas";
constexpr float kLogoFrameInterval = 0.07f;
constexpr int kLogoIntroFrames = 10;
constexpr int kLogoWindFrames = 12;

float loadingScreenHeight()
{
    return Boo::screen->getLogicalWidth() > 0
        ? 720.0f * Boo::screen->getLogicalHeight() / Boo::screen->getLogicalWidth() : 1600.0f;
}

// 以720x1600全面屏设计，较短屏幕的进度区域自动上移以保留安全距离。
Boo::Node2D* makeNode(Boo::Node* parent, const char* name,
    float x, float y, float width, float height)
{
    auto* node = new Boo::Node2D(name);
    node->setPosition(x, y, 0.0f);
    node->setSize(width, height);
    node->setAnchor(0.5f, 0.5f);
    parent->addChild(node);
    return node;
}

void addColor(Boo::Node2D* node, const char* color)
{
    auto* sprite = dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"));
    // sprite->setMaterial("shader/ui.mtl");
    sprite->setTexture(Boo::AssetBuiltinTexture::Default);
    sprite->setColor(color);
}

Boo::UIBMFontText* addText(Boo::Node2D* node, const char* value, int size, const char* color)
{
    auto* text = dynamic_cast<Boo::UIBMFontText*>(node->addComponent("UIBMFontText"));
    // text->setMaterial("shader/ui.mtl");
    text->setBMFont("fonts/ink.fnt");
    text->setSize(size);
    text->setLineHeight(size);
    text->setColor(color);
    text->setText(value);
    return text;
}
}

LoadUI::LoadUI(std::string name, Boo::Node* node, std::string uuid)
    : Boo::Component(name, node, uuid) {}

void LoadUI::OnAwake()
{
    auto* root = getNode();
    // 极高屏幕的留白底色，避免背景外出现黑边。
    addColor(makeNode(root, "Paper", 0, 0, 720, 2400), "#eee5d2ff");
    auto* bg = makeNode(root, "Background", 0, 0, 720, 1600);
    auto* sprite = dynamic_cast<Boo::UISprite*>(bg->addComponent("UISprite"));
    // sprite->setMaterial("shader/ui.mtl");
    sprite->setTexture("images/load/bg.png");
    _background = sprite;

    _barY = -std::min(800.0f, loadingScreenHeight() * 0.5f) + 150.0f;
    // 使用中心锚点并更新尺寸/中心位置；避免引擎的锚点偏移未随scale变化。
    addColor(makeNode(root, "ProgressBorder", 0, _barY, 544, 18), "#827761ff");
    addColor(makeNode(root, "ProgressTrack", 0, _barY, 540, 14), "#ded5c1ff");
    _fill = makeNode(root, "ProgressFill", -270, _barY, 0, 10);
    addColor(_fill, "#a84232ff");
    _status = addText(makeNode(root, "Status", 0, _barY + 43, 600, 44), "加载中 0%", 32, TextColors::Normal);
    _hint = addText(makeNode(root, "Hint", 0, _barY - 52, 600, 44), "", 26, TextColors::Normal);

    auto* retry = dynamic_cast<Boo::UIButton*>(root->addComponent("UIButton"));
    retry->setType(Boo::EUIButtonType::None);
    retry->setNormalScale(1, 1, 1);
    retry->setPressedScale(1, 1, 1);
    retry->setOnClickListener([this](Boo::FNodeTouchEvent&) {
        if (!_failed || !_onRetry) return;
        Boo::audioManager->playSound("audios/button.mp3");
        _onRetry();
    });
    setProgress(0, 1);
}

void LoadUI::showTitleLogo()
{
    if (_logo) return;
    _logoAtlas = dynamic_cast<Boo::AtlasAsset*>(Boo::assetManager->getAsset(kLogoAtlasPath, true));
    if (!_logoAtlas || !_logoAtlas->getTextureAsset()) return;

    const float logoY = std::clamp(loadingScreenHeight() * 0.5f - 270.0f, 0.0f, 230.0f);
    auto* logoNode = makeNode(getNode(), "TitleLogo", 0, logoY, 552.0f, 184.0f);
    _logo = dynamic_cast<Boo::UISprite*>(logoNode->addComponent("UISprite"));
    if (_logo) {
        _logo->setSizeMode(Boo::ESizeMode::Custom);
        _logo->setAtlasFrame(_logoAtlas, "0.png");
    }
}

void LoadUI::Update(float deltaTime)
{
    if (!_logo || deltaTime <= 0.0f) return;
    _logoElapsed += deltaTime;
    constexpr float introDuration = kLogoIntroFrames * kLogoFrameInterval;
    constexpr float loopDuration = kLogoWindFrames * kLogoFrameInterval;
    if (_logoElapsed >= introDuration + loopDuration) {
        _logoElapsed = introDuration + std::fmod(_logoElapsed - introDuration, loopDuration);
    }
    const int frame = std::min(static_cast<int>(_logoElapsed / kLogoFrameInterval),
                               kLogoIntroFrames + kLogoWindFrames - 1);
    if (frame == _logoFrame) return;
    _logoFrame = frame;
    _logo->setAtlasFrame(_logoAtlas, std::to_string(frame) + ".png");
}

void LoadUI::setProgress(int loaded, int total)
{
    _failed = false;
    const float progress = total > 0 ? std::clamp(float(loaded) / total, 0.0f, 1.0f) : 0.0f;
    _fill->setActive(progress > 0);
    const float width = 540.0f * progress;
    _fill->setSize(width, 10.0f);
    _fill->setPosition(-270.0f + width * 0.5f, _barY, 0.0f);
    _status->setText("加载中 " + std::to_string(int(progress * 100)) + "%");
    _hint->setText("");
}

void LoadUI::showFailure()
{
    _failed = true;
    _status->setText("资源加载失败");
    _hint->setText("点击再次加载");
}

void LoadUI::setRetryCallback(std::function<void()> callback)
{
    _onRetry = std::move(callback);
}


void LoadUI::setBackground(const std::string& path)
{
    if (_background) _background->setTexture(path);
}
