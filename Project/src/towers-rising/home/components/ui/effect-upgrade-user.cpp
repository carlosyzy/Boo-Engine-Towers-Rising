#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "effect-upgrade-user.h"
#include "../../../global/global-config.h"
#include "boo.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include <algorithm>
#include <utility>

namespace {
constexpr float kShowDuration = 0.40f;
constexpr float kPanelWidth = 600.0f;
constexpr float kPanelHeight = 360.0f;
constexpr float kPanelY = 150.0f;

Boo::Node2D* makeNode(Boo::Node* parent, const char* name,
    float x, float y, float width, float height)
{
    auto* node = new Boo::Node2D(name);
    node->setPosition(x, y, 0);
    node->setSize(width, height);
    node->setAnchor(0.5f, 0.5f);
    parent->addChild(node);
    return node;
}

Boo::UISprite* addSprite(Boo::Node2D* node, const std::string& path)
{
    auto* sprite = dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"));
    sprite->setSizeMode(Boo::ESizeMode::Custom);
    // sprite->setMaterial("shader/ui.mtl");
    SpriteResource::apply(sprite, path, true); // 升级奖励特效贴图非预载，异步加载
    return sprite;
}

Boo::UIBMFontText* addText(Boo::Node2D* node, const std::string& value,
    int size, const char* color = TextColors::Normal)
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

Boo::Node2D* makeReward(Boo::Node2D* parent, const char* name,
    const std::string& icon, Boo::UIBMFontText*& label)
{
    auto* item = makeNode(parent, name, 0, 0, 230, 100);
    addSprite(makeNode(item, "Icon", 0, 20, 60, 60), icon);
    label = addText(makeNode(item, "Text", 0, -31, 230, 40), "", 32);
    return item;
}
}

EffectUpgradeUser::EffectUpgradeUser(std::string name, Boo::Node* node, std::string uuid)
    : Boo::Component(name, node, uuid) {}

void EffectUpgradeUser::OnAwake()
{
    _createMask();
    _createPanel();
}

void EffectUpgradeUser::_createMask()
{
    auto* mask = makeNode(getNode(), "Mask", 0, 0, 720, 1600);
    addSprite(mask, Boo::AssetBuiltinTexture::Default)->setColor(0, 0, 0, 0.85f);
    // 面板和内容不拦截触摸，遮罩按钮覆盖整屏，包括面板区域。
    auto* button = dynamic_cast<Boo::UIButton*>(mask->addComponent("UIButton"));
    button->setType(Boo::EUIButtonType::None);
    button->setNormalScale(1, 1, 1);
    button->setPressedScale(1, 1, 1);
    button->setOnClickListener([this](Boo::FNodeTouchEvent&) {
        if (!_initialized || _closed) return;
        Boo::audioManager->playSound("audios/button.mp3");
        _close();
    });
}

void EffectUpgradeUser::_createPanel()
{
    _panel = makeNode(getNode(), "Panel", 0, kPanelY, kPanelWidth, kPanelHeight);
    _panel->setScale(0.5f, 0.5f, 1);
    addSprite(makeNode(_panel, "Bg", 0, 0, kPanelWidth, kPanelHeight),
        "images/home/home-atlas.atlas#effect-upgrade-user-bg.png");
    addText(makeNode(_panel, "Title", 0, 112, 440, 72), "恭喜升级", 60, TextColors::Positive);

    auto* msg = makeNode(_panel, "Msg", 0, 24, 450, 72);
    _fromLevel = addText(makeNode(msg, "FromLevel", -130, 0, 200, 64), "", 54);
    addSprite(makeNode(msg, "Arrow", 0, 0, 54, 56.4f), "images/home/home-atlas.atlas#popup-upgrade-arrow.png");
    _toLevel = addText(makeNode(msg, "ToLevel", 130, 0, 200, 64), "", 54, TextColors::Positive);

    auto* reward = makeNode(_panel, "Reward", 0, -90, 520, 110);
    const auto* gold = GlobalConfig::getBaseRewardConfig(static_cast<int>(EBaseRewardId::Gold));
    _goldItem = makeReward(reward, "Gold", gold ? gold->icon : "images/icons/icons-atlas.atlas#icon-gold.png", _goldText);
    _powerItem = makeReward(reward, "Power", "images/icons/icons-atlas.atlas#icon-power.png", _powerText);

    // Tips是根节点的子节点，位于面板背景下方，不在卷轴内部，也不随面板缩放。
    _tips = makeNode(getNode(), "Tips", 0, kPanelY - kPanelHeight * 0.5f - 50, 660, 44);
    addText(_tips, "点击空白位置关闭", 32, TextColors::White);
    _tips->setActive(false);
}

void EffectUpgradeUser::init(int fromLevel, int toLevel, int goldReward, int powerReward,
    std::function<void()> onClose)
{
    _onClose = std::move(onClose);
    _elapsed = 0;
    _initialized = true;
    _closed = false;
    _tips->setActive(true);
    _fromLevel->setText("Lv." + std::to_string(fromLevel));
    _toLevel->setText("Lv." + std::to_string(toLevel));

    const bool hasGold = goldReward > 0;
    const bool hasPower = powerReward > 0;
    _goldItem->setActive(hasGold);
    _powerItem->setActive(hasPower);
    _goldItem->setPosition(hasGold && hasPower ? -130.0f : 0.0f, 0, 0);
    _powerItem->setPosition(hasGold && hasPower ? 130.0f : 0.0f, 0, 0);
    _goldText->setText("金币x" + std::to_string(std::max(0, goldReward)));
    _powerText->setText("战力x" + std::to_string(std::max(0, powerReward)));
    _updateShowAnimation();
}

void EffectUpgradeUser::Update(float deltaTime)
{
    if (!_initialized || _closed) return;
    _elapsed += std::max(0.0f, deltaTime);
    _updateShowAnimation();
}

void EffectUpgradeUser::_updateShowAnimation()
{
    const float t = std::clamp(_elapsed / kShowDuration, 0.0f, 1.0f);
    const auto smoothStep = [](float value) { return value * value * (3 - 2 * value); };
    float scale;
    if (t < 0.48f) {
        scale = 0.5f + 0.56f * smoothStep(t / 0.48f);
    } else if (t < 0.76f) {
        scale = 1.06f - 0.08f * smoothStep((t - 0.48f) / 0.28f);
    } else {
        scale = 0.98f + 0.02f * smoothStep((t - 0.76f) / 0.24f);
    }
    _panel->setScale(scale, scale, 1);
}

void EffectUpgradeUser::_close()
{
    if (!_initialized || _closed) return;
    _closed = true;
    // 销毁后只使用回调副本；回调可能立即创建下一级提示。
    auto callback = std::move(_onClose);
    _onClose = nullptr;
    if (auto* node = getNode()) node->destroy();
    if (callback) callback();
}

void EffectUpgradeUser::OnDestroy()
{
    _onClose = nullptr;
}
