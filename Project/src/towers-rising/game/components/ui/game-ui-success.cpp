#include "game-ui-success.h"
#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "../../../towers-rising.h"
#include "../../game-entity.h"
#include "boo.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include <algorithm>
#include <array>
#include <cstdio>

namespace {
// Display palette from 夜墨山河, encoded in linear RGB for the game renderer.
constexpr auto kIvory = "#d8dec6";
constexpr auto kSilverBlue = "#768d9d";
constexpr auto kGold = "#a4763d";
constexpr auto kCoral = "#df482b";

enum class TextAnchor { Center, Left, Right };

Boo::Node2D* nodeAt(Boo::Node2D* parent, const std::string& name,
                    float x, float y, float width, float height)
{
    auto* node = new Boo::Node2D(name);
    node->setAnchor(0.5f, 0.5f);
    node->setSize(width, height);
    node->setPosition(x, y, 0);
    parent->addChild(node);
    return node;
}

void art(Boo::Node2D* parent, const char* reference, float x, float y)
{
    Boo::assetManager->getAsset(SpriteResource::assetPath(reference), true);
    const auto [width, height] = SpriteResource::originalSize(reference);
    if (width <= 0 || height <= 0) return;
    auto* node = nodeAt(parent, SpriteResource::frameName(reference), x, y,
                        static_cast<float>(width), static_cast<float>(height));
    if (auto* sprite = dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"))) {
        sprite->setSizeMode(Boo::ESizeMode::Custom);
        SpriteResource::apply(sprite, reference);
    }
}

void textAt(Boo::Node2D* parent, const char* name, float x, float y,
            int size, const std::string& value, const char* color, TextAnchor anchor = TextAnchor::Center)
{
    auto* node = nodeAt(parent, name, x, y, 0, 0);
    auto* text = dynamic_cast<Boo::UIBMFontText*>(node->addComponent("UIBMFontText"));
    if (!text) return;
    text->setBMFont("fonts/ink.fnt");
    text->setSize(size);
    text->setLineHeight(size);
    text->setColor(color);
    text->setText(value);

    if (anchor != TextAnchor::Center) {
        const float halfWidth = node->getSize().getWidth() * 0.5f;
        node->setPosition(x + (anchor == TextAnchor::Left ? halfWidth : -halfWidth), y, 0.0f);
    }
}

void number(Boo::Node2D* parent, const char* name, float x, float y,
            int fontSize, float width, const std::string& value, const char* color,
            TextAnchor anchor = TextAnchor::Center)
{
    const int size = std::min(fontSize, static_cast<int>(width / (0.59f * std::max<std::size_t>(1, value.size()))));
    textAt(parent, name, x, y, size, value, color, anchor);
}

std::string decimal(float value)
{
    char label[32];
    std::snprintf(label, sizeof(label), "%.1f", static_cast<double>(value));
    std::string result(label);
    if (result.ends_with(".0")) result.resize(result.size() - 2);
    return result;
}
}

GameUISuccess::GameUISuccess(std::string name, Boo::Node* node, std::string uuid)
    : GameUISuccess(name, node, uuid, true) {}

GameUISuccess::GameUISuccess(std::string name, Boo::Node* node, std::string uuid, bool win)
    : Boo::Component(name, node, uuid), _win(win) {}

void GameUISuccess::OnAwake()
{
    auto* root = dynamic_cast<Boo::Node2D*>(getNode());
    if (!root) return;

    const auto& report = GameEntity::battleReport;
    const auto& stats = report.player;
    const auto* killColor = _win ? TextColors::Positive : kCoral;
    const auto* valueColor = _win ? TextColors::Positive : kIvory;
    const auto* titleColor = _win ? kIvory : TextColors::Negative;
    const float viewHeight = Boo::screen->getPhysicalWidth() > 0
        ? 720.0f * Boo::screen->getPhysicalHeight() / Boo::screen->getPhysicalWidth()
        : 1280.0f;
    const float backdropHeight = std::max(1600.0f, viewHeight);
    auto* mask = nodeAt(root, "mask", 0, 0, backdropHeight * 0.45f, backdropHeight);
    if (auto* sprite = dynamic_cast<Boo::UISprite*>(mask->addComponent("UISprite"))) {
        sprite->setSizeMode(Boo::ESizeMode::Custom);
        SpriteResource::apply(sprite, "images/game/night-landscape.png");
        sprite->setAlpha(0.98f);

    }
    mask->addComponent("UIInputEventIntercept");
    auto* panel = nodeAt(root, "panel", 0, 0, 720, 1280);

    const float panelScale = std::min(1.0f, viewHeight / 1280.0f);
    panel->setScale(panelScale, panelScale, 1.0f);

    const std::string stage = std::to_string(report.level);
    const float stageOffset = 18.0f + static_cast<float>(stage.size()) * 10.0f;
    textAt(panel, "StagePrefix", -stageOffset, 473, 39, "第", kSilverBlue);
    number(panel, "StageNumber", 0, 473, 39, 76, stage, kSilverBlue);
    textAt(panel, "StageSuffix", stageOffset, 473, 39, "关", kSilverBlue);
    textAt(panel, "Title", 0, 400, 105, _win ? "闯关成功" : "闯关失败", titleColor);
    art(panel, "images/game/game-atlas.atlas#night-cloud-left.png", -202, 400);
    art(panel, "images/game/game-atlas.atlas#night-cloud-right.png", 202, 400);
    art(panel, "images/game/game-atlas.atlas#night-title-rule.png", 0, 344);

    textAt(panel, "RecordHeading", 0, 283, 43, "本局战绩", kGold);
    number(panel, "Kills", -21, 191, 152, 262, std::to_string(report.kills), killColor);
    textAt(panel, "KillLabel", 129, 160, 41, "击杀", kSilverBlue);

    const std::array<const char*, 4> recordLabels = {
        "暴击次数", "闪避次数", "玩家承伤", "主屋承伤"
    };
    const std::array<long long, 4> recordValues = {
        report.criticalHits, report.dodges, report.playerDamageTaken, report.buildingDamageTaken
    };
    for (std::size_t i = 0; i < recordLabels.size(); ++i) {
        const float x = -246.0f + static_cast<float>(i) * 164.0f;
        textAt(panel, "RecordLabel", x, 75, 36, recordLabels[i], kSilverBlue);
        number(panel, "RecordValue", x, 31, 52, 150, std::to_string(recordValues[i]), valueColor);
    }
    art(panel, "images/game/night-section-rule.png", 0, -29);
    textAt(panel, "AttributeHeading", 0, -82, 43, "局内属性", kGold);
    const std::array<const char*, 6> attributeLabels = {
        "攻击力", "最大生命", "攻击速度", "移动速度", "暴击率", "闪避率"
    };
    const std::array<std::string, 6> attributeValues = {
        std::to_string(stats.attack), std::to_string(stats.maxHp),
        decimal(stats.attackCd > 0 ? 1.0f / stats.attackCd : 0.0f),
        std::to_string(stats.moveSpeed), decimal(stats.crit * 100.0f) + "%", decimal(stats.dodge * 100.0f) + "%"
    };
    for (std::size_t i = 0; i < attributeLabels.size(); ++i) {
        const float left = i % 2 == 0 ? -262.0f : 15.0f;
        const float right = left + 235.0f;
        const float y = -157.0f - static_cast<float>(i / 2) * 73.0f;
        textAt(panel, "AttributeLabel", left, y, 36, attributeLabels[i], kSilverBlue, TextAnchor::Left);
        if (i == 2) {
            number(panel, "AttackSpeedValue", right - 57, y, 46, 75, attributeValues[i],
                   valueColor, TextAnchor::Right);
            textAt(panel, "SpeedUnit", right, y, 25, "次/秒", kSilverBlue, TextAnchor::Right);
        } else {
            number(panel, "AttributeValue", right, y, 46, 108, attributeValues[i],
                   valueColor, TextAnchor::Right);
        }
    }

    auto* buttonNode = nodeAt(panel, "ReturnButton", 0, -465, 312, 82);
    art(buttonNode, "images/game/game-atlas.atlas#night-return-button.png", 0, 0);
    textAt(buttonNode, "ReturnLabel", 0, 1, 43, "返回主界面", kIvory);
    if (auto* button = dynamic_cast<Boo::UIButton*>(buttonNode->addComponent("BattleButton"))) {
        button->setType(Boo::EUIButtonType::Scale);
        button->setOnClickListener([this](Boo::FNodeTouchEvent&) {
            Boo::audioManager->playSound("audios/button.mp3");
            _close();
        });
    }
}

void GameUISuccess::_close()
{
    if (_closing) return;
    _closing = true;
    if (auto* game = TowersRising::getInstance()) game->openHomeScene();
}
