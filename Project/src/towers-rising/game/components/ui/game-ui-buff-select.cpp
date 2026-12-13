#include "../../../global/text-colors.h"
#include "../game-mgr.h"
#include "game-ui-buff-select.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"

#include "../../../global/global-config.h"
#include "../../../core/sprite-resource.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <sstream>

namespace {
Boo::Node2D* makeNode(Boo::Node* parent, const std::string& name,
                      float x, float y, float width, float height)
{
    auto* node = new Boo::Node2D(name);
    node->setPosition(x, y, 0);
    node->setSize(width, height);
    node->setAnchor(0.5f, 0.5f);
    parent->addChild(node);
    return node;
}

Boo::UISprite* rectangle(Boo::Node2D* node, float r, float g, float b, float a = 1)
{
    auto* sprite = dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"));
    if (sprite) {
        sprite->setSizeMode(Boo::ESizeMode::Custom);
        sprite->setTexture(Boo::AssetBuiltinTexture::Default);
        sprite->setColor(r, g, b, a);
    }
    return sprite;
}

Boo::UIBMFontText* label(Boo::Node* parent, const std::string& name,
                         float x, float y, float width, float height,
                         int size, const std::string& text)
{
    auto* node = makeNode(parent, name, x, y, width, height);
    auto* font = dynamic_cast<Boo::UIBMFontText*>(node->addComponent("UIBMFontText"));
    if (font) {
        font->setBMFont("fonts/ink.fnt");
        font->setSize(size);
        font->setLineHeight(size + 6);
        font->setColor(TextColors::Normal);
        font->setText(text);
    }
    return font;
}

// Each decoration is a complete authored image, rather than assembled line Sprites.
void ornament(Boo::Node* parent, const std::string& name, float x, float y, float width)
{
    auto* sprite = rectangle(makeNode(parent, name, x, y, width, 14), 1, 1, 1);
    if (sprite) SpriteResource::apply(sprite, "images/game/game-atlas.atlas#buff-a-ornament.png");
}

void border(Boo::Node* parent, const std::string& name, float x, float y, float w, float h)
{
    auto* sprite = rectangle(makeNode(parent, name, x, y, w, h), 1, 1, 1);
    if (sprite) SpriteResource::apply(sprite, "images/game/game-atlas.atlas#buff-a-bonus.png");
}

std::string percent(const BuffConfig& buff, const char* key)
{
    auto it = buff.values.find(key);
    return std::to_string(static_cast<int>(std::round((it == buff.values.end() ? 0 : it->second)*100))) + "%";
}

std::vector<std::string> bonuses(int id, const BuffConfig& b)
{
    switch (id) {
    case 3000: return {"灼烧 " + percent(b,"damage_ratio"), "持续3次"};
    case 3001: return {"禁锢 0.5秒"};
    case 3002: return {"连锁3个目标", "伤害 " + percent(b,"damage_ratio")};
    case 3003: return {"基础暴击 " + percent(b,"crit_chance")};
    case 3004: return {"双方回血 " + percent(b,"leech_ratio")};
    case 3005: return {"水泡每0.25秒扣血", "敌人伤害减半"};
    case 3006: return {"每第3发主箭触发风波", "击退112.5，眩晕0.6秒"};
    default: return {};
    }
}

std::string displayName(std::string name)
{
    const auto at = name.find('(');
    if (at != std::string::npos) {
        name.replace(at, 1, "·");
        if (!name.empty() && name.back() == ')') name.pop_back();
    }
    return name;
}

// Font renderer has no automatic wrapping. Keep UTF-8 characters intact.
std::string wrap(const std::string& text)
{
    std::string result;
    float width = 0;
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = text[i];
        const size_t length = c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : c >= 0xc0 ? 2 : 1;
        const float advance = length == 1 ? 0.5f : 1.0f;
        if (c == '\n') width = 0;
        else {
            if (width + advance > 18) { result += '\n'; width = 0; }
            width += advance;
        }
        result.append(text, i, length);
        i += length;
    }
    return result;
}
}

UIGameBuffSelect::UIGameBuffSelect(std::string name, Boo::Node* node, std::string uuid)
    : Boo::Component(name, node, uuid) {}

void UIGameBuffSelect::OnAwake()
{
    auto* root = getNode();
    // Pale edge ink and a warm translucent paper texture leave the center clear.
    auto* paperVeil = rectangle(makeNode(root, "PaperVeil", 0, 0, 720, 1600), 1, 1, 1, 0.65f);
    if (paperVeil) paperVeil->setTexture("images/game/buff-a-paper-veil.png");
    label(root, "Title", 0, 340, 650, 120, 96, "本局赐福");
    label(root, "Subtitle", 0, 250, 400, 54, 40, "本局持续生效");
    ornament(root, "SubtitleLeft", -250, 250, 85);
    ornament(root, "SubtitleRight", 250, 250, 85);

    _viewport = makeNode(root, "ReelViewport", 0, 65, 580, 270);
    _viewport->addComponent("UIMask");
    label(root, "ReelLeft", -320, 65, 40, 70, 60, "〈");
    label(root, "ReelRight", 320, 65, 40, 70, 60, "〉");
    _buffName = label(root, "SelectedName", 0, -130, 360, 70, 58, "");
    _nameOrnaments = makeNode(root, "NameOrnaments", 0, -130, 600, 20);
    ornament(_nameOrnaments, "Left", -220, 0, 85);
    ornament(_nameOrnaments, "Right", 220, 0, 85);
    _nameOrnaments->setActive(false);
    _bonusRoot = makeNode(root, "Bonuses", 0, -225, 600, 66);
    _bonusRoot->setActive(false);
    _description = label(root, "Description", 0, -330, 610, 112, 34, "Buff获取中……");
    _confirmButton = makeNode(root, "Confirm", 0, -475, 360, 88);
    auto* confirmSprite = rectangle(_confirmButton, 1, 1, 1);
    if (confirmSprite) confirmSprite->setAtlasFrame("images/home/home-atlas.atlas", "BtnClick.png");
    if (auto* text = label(_confirmButton, "Text", 0, 0, 340, 70, 50, "确认Buff"))
        text->setColor(TextColors::White);
    auto* button = dynamic_cast<Boo::UIButton*>(_confirmButton->addComponent("BattleButton"));
    if (button) {
        button->setType(Boo::EUIButtonType::Scale);
        button->setOnClickListener([this](Boo::FNodeTouchEvent&) {
            if (!_settled || _consumed || _confirmed) return;
            Boo::audioManager->playSound("audios/button.mp3");
            _confirmed = true;
        });
    }
    _confirmButton->setActive(false);
}

bool UIGameBuffSelect::start(const std::vector<int>& ids, int selectedId,
                            std::function<void(int)> onConfirm)
{
    if (_started || !_viewport || ids.empty()) return false;
    auto target = std::find(ids.begin(), ids.end(), selectedId);
    if (target == ids.end()) return false;
    for (int id : ids) if (!GlobalConfig::getBuffConfig(id)) return false;
    _ids = ids;
    _targetIndex = static_cast<int>(target - ids.begin());
    _onConfirm = std::move(onConfirm);
    for (size_t i = 0; i < ids.size(); ++i) {
        const auto* buff = GlobalConfig::getBuffConfig(ids[i]);
        auto* item = makeNode(_viewport, "Buff" + std::to_string(ids[i]), 0, 0, 110, 176);
        auto* card = rectangle(item, 1, 1, 1);
        if (card) card->setTexture("images/game/buff-a-card.png");
        _itemSprites.push_back(card);
        auto* outline = makeNode(item, "SelectedBorder", 0, 0, 112, 178);
        auto* selectedCard = rectangle(outline, 1, 1, 1);
        if (selectedCard) SpriteResource::apply(selectedCard, "images/game/game-atlas.atlas#buff-a-selected-card.png");
        outline->setActive(false);
        // Config resources support both standalone textures and atlas frames.
        auto* icon = rectangle(makeNode(item, "Icon", 0, 20, 86, 86), 1, 1, 1);
        SpriteResource::apply(icon, buff->icon);
        std::string element = buff->name;
        const auto begin = element.find('('), end = element.find(')');
        if (begin != std::string::npos && end != std::string::npos)
            element = element.substr(begin + 1, end - begin - 1);
        label(item, "Name", 0, -53, 106, 42, 32, element);
        _items.push_back(item);
    }
    _started = true;
    _refreshReel();
    return true;
}

float UIGameBuffSelect::_scrollProgress(float time)
{
    // Analytic speed integral keeps the two-second reel independent of frame rate.
    const auto smoothIntegral = [](float u) { return u * u * u - 0.5f * u * u * u * u; };
    const float t = std::clamp(time / _rollDuration(), 0.0f, 1.0f) * 4.0f;
    const float area = 0.5f * 0.06f + 0.7f * 0.53f + 1.0f + 1.8f * 0.5f;
    float distance = 0;
    if (t < 0.5f) distance = t * 0.06f;
    else if (t < 1.2f) {
        const float u = (t - 0.5f) / 0.7f;
        distance = 0.03f + 0.7f * (0.06f * u + 0.94f * smoothIntegral(u));
    } else if (t < 2.2f) distance = 0.03f + 0.371f + t - 1.2f;
    else {
        const float u = (t - 2.2f) / 1.8f;
        distance = 0.03f + 0.371f + 1.0f + 1.8f * (u - smoothIntegral(u));
    }
    return time >= _rollDuration() ? 1.0f : std::clamp(distance / area, 0.0f, 1.0f);
}

float UIGameBuffSelect::_itemX(int index, float distance, int count)
{
    const float cycle = count * kItemSpacing;
    float x = std::fmod(index * kItemSpacing - distance + cycle * 0.5f, cycle);
    if (x < 0) x += cycle;
    return x - cycle * 0.5f;
}

void UIGameBuffSelect::_refreshReel()
{
    const int count = static_cast<int>(_ids.size());
    const float distance = _scrollProgress(_elapsed) * (3 * count + _targetIndex) * kItemSpacing;
    for (int i = 0; i < count; ++i) {
        const float x = _itemX(i, distance, count);
        // The focus grows continuously while crossing the center, not only after stopping.
        const float focus = std::max(0.0f, 1.0f - std::abs(x) / kItemSpacing);
        const float scale = 0.88f + 0.47f * focus;
        const float spread = x == 0 ? 0 : std::copysign(24.0f * std::min(std::abs(x)/kItemSpacing, 1.0f), x);
        _items[i]->setPosition(x + spread, 0, 0);
        _items[i]->setScale(scale, scale, 1.0f);
        if (auto* outline = _items[i]->getChildByName("SelectedBorder"))
            outline->setActive(focus > 0.95f);

    }
}

void UIGameBuffSelect::Update(float deltaTime)
{
    if (!GameMgr::applyBattleTime(deltaTime)) return;
    if (!_started || _consumed) return;
    if (!_settled) {
        _elapsed = std::min(_rollDuration(), _elapsed + std::max(0.0f, deltaTime));
        _settled = _elapsed >= _rollDuration();
        _refreshReel();
        if (_settled) {
            const auto* buff = GlobalConfig::getBuffConfig(_ids[_targetIndex]);
            if (_buffName) _buffName->setText(displayName(buff->name));
            if (_nameOrnaments) _nameOrnaments->setActive(true);
            if (_description) _description->setText(wrap(buff->msg));
            const auto stats = bonuses(_ids[_targetIndex], *buff);
            for (size_t i = 0; i < stats.size() && i < 2; ++i) {
                const float x = stats.size() == 1 ? 0.0f : (i == 0 ? -155.0f : 155.0f);
                border(_bonusRoot, "BonusFrame" + std::to_string(i), x, 0, 285, 62);
                label(_bonusRoot, "BonusText" + std::to_string(i), x, 0, 275, 54, 32, stats[i]);
            }
            _bonusRoot->setActive(!stats.empty());
            _confirmButton->setActive(true);
        }
    }
    // Consume on Update, never destroy UI within a touch dispatch.
    if (_settled && _confirmed) {
        _consumed = true;
        const int selectedId = _ids[_targetIndex];
        auto callback = std::move(_onConfirm);
        _confirmButton->setActive(false);
        getNode()->destroy();
        if (callback) callback(selectedId);
    }
}

void UIGameBuffSelect::OnDestroy()
{
    _onConfirm = nullptr;
    _consumed = true;
}

float UIGameBuffSelect::_rollDuration() {return GlobalConfig::rule("opening_roll_duration");}
