#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "game-ui-addition-select-item.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include "../../../global/global-config.h"
#include "../game-mgr.h"
#include <random>
#include <cmath>
#include <algorithm>

// 图标槽尺寸(像素)
static const float kIconSize = 132.0f;

// 槽位间距(一格，滚动容器只露中间格；需>=mask尺寸避免相邻槽重叠)
static const float kSlotSpacing = 156.0f;

// 匀速段滚动速度(像素/秒)
static const float kScrollSpeed = 960.0f;

// 图标滚动容器在卡片内的y(上半部)
static const float kIconScrollY = 40.0f;

// 名字在卡片内的y(偏下)
static const float kNameY = 150.0f; // 名字节点y(设计稿下移5px对齐卡底)

// 最少滚动圈数(整圈=候选数格)
static const int kMinLoops = 4;

// 每张卡片的启动延迟(秒)：卡片序号x该值，错峰依次启动/停止
static const float kStartDelayPerCard = 0.25f;

// mask裁剪区域尺寸
static const float kMaskSize = 150.0f;

UIGameAdditionSelectItem::UIGameAdditionSelectItem(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_optionId(0)
	, _m_ndIconScroll(nullptr)
	, _m_ndSelectFrame(nullptr)
	, _m_nameText(nullptr)
	, _m_scrolling(false)
	, _m_startDelay(0.0f)
	, _m_focusIdx(0)
	, _m_offset(0.0f)
	, _m_stepsLeft(0)
	, _m_nameShownIdx(-1)
	, _m_selected(false)
{
	for (int i = 0; i < 3; i++) {
		_m_ndSlots[i] = nullptr;
		_m_slotCandidate[i] = 0;
	}
}

UIGameAdditionSelectItem::~UIGameAdditionSelectItem() {}

void UIGameAdditionSelectItem::OnAwake()
{
	_createNodes();
}

void UIGameAdditionSelectItem::OnEnable() {}

void UIGameAdditionSelectItem::Update(float deltaTime)
{
	if (!GameMgr::applyBattleTime(deltaTime)) return;
	_updateScroll(deltaTime);
}

void UIGameAdditionSelectItem::LateUpdate(float deltaTime) {}

void UIGameAdditionSelectItem::OnDisable() {}

void UIGameAdditionSelectItem::OnDestroy() {}

// 选中态显示：显示深红描边；scaleUp=true时卡片整体放大10%
void UIGameAdditionSelectItem::setSelected(bool selected, bool scaleUp)
{
	_m_selected = selected;
	if (!_node) return;
	// Equal-sized cards keep the three-column grid stable.
    const float scale = 1.0f;
    const std::string texture = selected ? "images/game/game-atlas.atlas#addition-a-selected-card.png" : "images/game/game-atlas.atlas#addition-a-card.png";
    if (auto* sprite = dynamic_cast<Boo::UISprite*>(_node->getComponent("UISprite")))
        SpriteResource::apply(sprite, texture);
    if (auto* button = dynamic_cast<Boo::UIButton*>(_node->getComponent("BattleButton"))) {
        button->setNormalTexture(texture);
        button->setPressedTexture(texture);
    }
	_node->setScale(scale, scale, 1.0f);
	if (_m_ndSelectFrame) {
		_m_ndSelectFrame->setActive(selected);
	}
}

void UIGameAdditionSelectItem::setData(int optionId, const std::vector<int>& candidateIds, int cardIndex)
{
	_m_optionId = optionId;
    if (_m_kindText) _m_kindText->setText(GameMgr::isSkillAddition(optionId) ? "技能" : "加成");
    if (_m_descriptionText) _m_descriptionText->setText("");
    if (_m_valueText) _m_valueText->setText("");
    // The predetermined result fixes this column's type for its entire animation.
    // Sanitize at the card boundary too, so a mixed caller list can never leak across types.
    const bool skillColumn = GameMgr::isSkillAddition(optionId);
    _m_candidates.clear();
    for (int id : candidateIds) {
        const bool valid = skillColumn ? GameMgr::isSkillAddition(id) : GameMgr::isAttributeAddition(id);
        if (valid && std::find(_m_candidates.begin(), _m_candidates.end(), id) == _m_candidates.end())
            _m_candidates.push_back(id);
    }
    if (skillColumn || _m_candidates.size() != 3 ||
        std::find(_m_candidates.begin(), _m_candidates.end(), optionId) == _m_candidates.end()) {
        static std::mt19937 random(std::random_device{}());
        _m_candidates = GameMgr::rollAdditionIcons(optionId, random);
    }
    _m_nameShownIdx = -1;
	setSelected(false, false);
	// 错峰启动：卡片序号越大越晚启动(同时长滚动则依次停止，左卡先停右卡后停)
	_m_startDelay = cardIndex * kStartDelayPerCard;
	_startScroll();
}

// 创建图标滚动容器(三个图标槽)与名字节点
void UIGameAdditionSelectItem::_createNodes()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// 图标滚动容器：mask裁剪区域80x80，只露中间聚焦格，
	// 三个图标槽上下排布(槽间距90)，滚动时上下槽被mask裁掉
	_m_ndIconScroll = new Boo::Node2D("IconScroll");
	_m_ndIconScroll->setPosition(0.0f, kIconScrollY, 0.0f);
	_m_ndIconScroll->setSize(kMaskSize, kMaskSize);
	_m_ndIconScroll->setAnchor(0.5f, 0.5f);
	node->addChild(_m_ndIconScroll);
	// 模板遮罩：裁剪子节点(三个图标槽)到本节点区域
	_m_ndIconScroll->addComponent("UIMask");

	// 三个图标槽：0=上(+90) 1=中(聚焦) 2=下(-90)
	for (int i = 0; i < 3; i++) {
		Boo::Node2D* slot = new Boo::Node2D("Icon" + std::to_string(i));
		slot->setPosition(0.0f, kSlotSpacing * (1 - i), 0.0f);
		slot->setSize(kIconSize, kIconSize);
		slot->setAnchor(0.5f, 0.5f);
		_m_ndIconScroll->addChild(slot);
		auto* iconSprite = dynamic_cast<Boo::UISprite*>(slot->addComponent("UISprite"));
        if (iconSprite) iconSprite->setSizeMode(Boo::ESizeMode::Custom);
		_m_ndSlots[i] = slot;
	}

	// 名字节点：偏下位置，不滚动(跟随聚焦刷新)
	Boo::Node2D* nameNode = new Boo::Node2D("Text");
	nameNode->setPosition(0.0f, kNameY, 0.0f);
	nameNode->setSize(184.0f, 44.0f);
	nameNode->setAnchor(0.5f, 0.5f);
	node->addChild(nameNode);
	_m_nameText = dynamic_cast<Boo::UIBMFontText*>(nameNode->addComponent("UIBMFontText"));
	if (_m_nameText) {
		// _m_nameText->setMaterial("shader/ui.mtl");
		_m_nameText->setBMFont("fonts/ink.fnt");
		_m_nameText->setSize(32);
		_m_nameText->setLineHeight(44);
		_m_nameText->setColor(TextColors::Normal);
		_m_nameText->setText("");
	}

    const auto makeText = [node](const char* name, float y, float width, float height, int size) {
        auto* child = new Boo::Node2D(name);
        child->setPosition(0, y, 0);
        child->setSize(width, height);
        child->setAnchor(0.5f, 0.5f);
        node->addChild(child);
        auto* text = dynamic_cast<Boo::UIBMFontText*>(child->addComponent("UIBMFontText"));
        if (text) {
            text->setBMFont("fonts/ink.fnt");
            text->setSize(size);
            text->setLineHeight(size + 7);
            text->setColor(TextColors::Normal);
        }
        return text;
    };
    auto* divider = new Boo::Node2D("Divider");
    divider->setPosition(0, -55, 0);
    divider->setSize(85, 14);
    divider->setAnchor(0.5f, 0.5f);
    node->addChild(divider);
    if (auto* sprite = dynamic_cast<Boo::UISprite*>(divider->addComponent("UISprite"))) {
        sprite->setSizeMode(Boo::ESizeMode::Custom);
        SpriteResource::apply(sprite, "images/game/game-atlas.atlas#buff-a-ornament.png");
    }
    _m_valueText = makeText("Value", -100, 184, 54, 40);
    if (_m_valueText) _m_valueText->setColor(TextColors::Positive);
    _m_descriptionText = makeText("Description", -157, 184, 80, 26);

	// 点击响应：UIButton转发给父级(单选管理)
	node->addComponent("BattleButton");
	Boo::UIButton* btn = dynamic_cast<Boo::UIButton*>(node->getComponent("BattleButton"));
	if (btn) {
        btn->setType(Boo::EUIButtonType::None);
		btn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			// 滚动未结束前卡片不可点击
			if (_m_scrolling) return;
			Boo::audioManager->playSound("audios/button.mp3");
			if (_m_onClick) {
				_m_onClick(this);
			}
		});
	}
}

// 启动滚动：随机初始聚焦，滚动若干整圈+对齐步数后停在卡片分配的选项上
void UIGameAdditionSelectItem::_startScroll()
{
	int n = (int)_m_candidates.size();
	if (n <= 0 || !_m_ndIconScroll) return;

	// 目标：本卡片选项在候选序列中的索引
	int targetIdx = 0;
	for (int i = 0; i < n; i++) {
		if (_m_candidates[i] == _m_optionId) {
			targetIdx = i;
			break;
		}
	}

	// 随机初始聚焦(三个卡片起始画面不同)
	static std::mt19937 rng(std::random_device{}());
	_m_focusIdx = (int)(rng() % (unsigned)n);

	// 每越一格聚焦索引-1：总步数 = 整圈数*n + 初始聚焦到目标的步数
	int alignSteps = ((_m_focusIdx - targetIdx) % n + n) % n;
	_m_stepsLeft = kMinLoops * n + alignSteps;
	_m_offset = 0.0f;
	_m_scrolling = true;

	_arrangeSlots();
	_refreshName();
	_updateSlotPositions();
}

// 滚动推进：先扣启动延迟(错峰)，内容向下移动，越格时聚焦索引-1并重排槽内容
// (刷新两个不可见槽+名字)，剩最后一格时随剩余距离衰减，越完最后一格正好
// 对齐聚焦位并停止
void UIGameAdditionSelectItem::_updateScroll(float deltaTime)
{
	if (!_m_scrolling) return;
	int n = (int)_m_candidates.size();
	if (n <= 0) return;

	// 错峰启动倒计时：未到启动时间保持静止
	if (_m_startDelay > 0.0f) {
		_m_startDelay -= deltaTime;
		return;
	}

	// 末格减速：速度随剩余距离衰减(保底防止拖太长)
	float speed = kScrollSpeed;
	if (_m_stepsLeft <= 1) {
		float remain = kSlotSpacing - _m_offset;
		speed = 80.0f + kScrollSpeed * (remain / kSlotSpacing);
	}

	_m_offset += speed * deltaTime;
	while (_m_offset >= kSlotSpacing) {
		// 越过一格：聚焦索引-1(上面候选进入聚焦位)，对齐瞬间重排
		_m_offset -= kSlotSpacing;
		_m_focusIdx = ((_m_focusIdx - 1) % n + n) % n;
		_arrangeSlots();
		_m_stepsLeft--;
		if (_m_stepsLeft <= 0) {
			// 最后越格：offset归零正好对齐聚焦位，滚动结束
			_m_offset = 0.0f;
			_m_scrolling = false;
            if (_m_valueText) {
                std::string value;
                if (const auto* config = GlobalConfig::getAdditionConfig(_m_optionId))
                    value = "+" + std::to_string(static_cast<int>(std::round(config->value * 100))) + "%";
                switch (static_cast<EAdditionId>(_m_optionId)) {
                case EAdditionId::RecoverHp: value = std::to_string(static_cast<int>(std::round(GlobalConfig::rule("heal_min") * 100))) + "%~" + std::to_string(static_cast<int>(std::round(GlobalConfig::rule("heal_max") * 100))) + "%"; break;
                case EAdditionId::Split: value = "+2支箭"; break;
                case EAdditionId::Pierce: value = "穿透"; break;
                case EAdditionId::Double: value = "+1支箭"; break;
                default: break;
                }
                _m_valueText->setText(value);
            }
            if (_m_descriptionText) {
                std::string description;
                switch (static_cast<EAdditionId>(_m_optionId)) {
                case EAdditionId::AttackRange: description = "提高攻击距离"; break;
                case EAdditionId::Attack: description = "提高箭矢\n造成的伤害"; break;
                case EAdditionId::MoveSpeed: description = "移动更加灵活"; break;
                case EAdditionId::RecoverHp: description = "恢复已损失\n的生命"; break;
                case EAdditionId::Dodge: description = "更容易闪避\n受到的攻击"; break;
                case EAdditionId::AttackSpeed: description = "缩短攻击间隔"; break;
                case EAdditionId::Crit: description = "提高触发\n暴击的概率"; break;
                case EAdditionId::Split: description = "两侧各增加\n一支箭"; break;
                case EAdditionId::Pierce: description = "箭穿透目标"; break;
                case EAdditionId::Double: description = "主方向增加\n一支并排箭"; break;
                default: break;
                }
                _m_descriptionText->setText(description);
            }

			break;
		}
	}
	_updateSlotPositions();
	// 名字每帧对齐中间视觉主体：偏移过半时中间主体已是上方进入的候选
	_refreshName();
}

// 按当前聚焦重排三槽内容：上=聚焦-1 中=聚焦 下=聚焦+1(循环取模)
void UIGameAdditionSelectItem::_arrangeSlots()
{
	int n = (int)_m_candidates.size();
	if (n <= 0) return;
	_m_slotCandidate[0] = ((_m_focusIdx - 1) % n + n) % n;
	_m_slotCandidate[1] = _m_focusIdx;
	_m_slotCandidate[2] = (_m_focusIdx + 1) % n;
	for (int i = 0; i < 3; i++) {
		_refreshSlotIcon(i);
	}
}

// 槽位y = 基础槽位y - 格内偏移(内容整体向下移动)
void UIGameAdditionSelectItem::_updateSlotPositions()
{
	for (int i = 0; i < 3; i++) {
		if (!_m_ndSlots[i]) continue;
		_m_ndSlots[i]->setPosition(0.0f, kSlotSpacing * (1 - i) - _m_offset, 0.0f);
	}
}

// 刷新槽位图标(候选未配图时暂用引擎默认图)
void UIGameAdditionSelectItem::_refreshSlotIcon(int slot)
{
	if (!_m_ndSlots[slot]) return;
	Boo::UISprite* sprite = dynamic_cast<Boo::UISprite*>(
		_m_ndSlots[slot]->getComponent("UISprite"));
	if (!sprite) return;
	std::string icon = _candidateIcon(_m_slotCandidate[slot]);
	if (icon.empty()) {
		// sprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(sprite, Boo::AssetBuiltinTexture::Default);
		return;
	}
	// sprite->setMaterial("shader/ui.mtl");
	SpriteResource::apply(sprite, icon);
}

// 名字刷新为中间视觉主体对应的候选：
// 偏移未过半时中槽(聚焦)是主体；过半后上方槽(聚焦-1，正在进入)是主体。
// 记录上次显示的候选索引，变化才真正setText(避免每帧重设文本)
void UIGameAdditionSelectItem::_refreshName()
{
	if (!_m_nameText) return;
	int n = (int)_m_candidates.size();
	if (n <= 0) return;
	int idx = _m_offset >= kSlotSpacing * 0.5f
	          ? ((_m_focusIdx - 1) % n + n) % n
	          : _m_focusIdx;
	if (idx == _m_nameShownIdx) return;
	_m_nameShownIdx = idx;
	_m_nameText->setText(_candidateName(idx));
}

// 候选图标路径：取配置icon字段；未配置返回空(由调用方用默认图兜底)
std::string UIGameAdditionSelectItem::_candidateIcon(int candidateIdx) const
{
    return GameMgr::additionIcon(_m_candidates[candidateIdx]);
}

std::string UIGameAdditionSelectItem::_candidateName(int candidateIdx) const
{
    return GameMgr::additionName(_m_candidates[candidateIdx]);
}
