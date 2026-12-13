#include "../../global/text-colors.h"
#include "../../core/sprite-resource.h"
#include "ui-popup-reward.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include "core/components/ui/ui-input-event-intercept.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
constexpr int kRewardsPerRow = 4;
constexpr int kMaxRewardRows = 2;
constexpr int kRewardsPerPage = kRewardsPerRow * kMaxRewardRows;
constexpr float kColumnSpacing = 110.0f;
constexpr float kRowSpacing = 124.0f;
constexpr float kPanelWidth = 600.0f;
constexpr float kBasePanelHeight = 480.0f; // 卷轴图600x480(原420，中部加高60)
// 标题以62号字为基准，下移字高的三分之一。
constexpr float kTitleTopInset = 55.0f + 62.0f / 3.0f + 10.0f + 15.0f; // +15：整体再下移15px
// 两行整体上移20(-50→-30)；单行取两行中间位置(即两行网格中心，同为-30)
constexpr float kSingleRowContentOffsetY = -30.0f;
constexpr float kTwoRowContentOffsetY = -30.0f;
}

UIPopupReward::UIPopupReward(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_title("")
	, _m_ndMask(nullptr)
	, _m_ndPanel(nullptr)
	, _m_ndBg(nullptr)
	, _m_ndContent(nullptr)
	, _m_ndTitle(nullptr)
	, _m_isAnimating(false)
	, _m_isHiding(false)
	, _m_animTime(0.0f)
	, _m_animDuration(0.15f)
	, _m_animFromScale(0.5f)
	, _m_animToScale(1.0f)
{
}

UIPopupReward::~UIPopupReward() {}

void UIPopupReward::OnAwake()
{
	_createMask();
	_createPanel();
	_m_ndMask->setActive(false);
	_m_ndPanel->setActive(false);
	_m_ndCloseHint->setActive(false);
	// 不播动画，首次show时弹出
}

void UIPopupReward::OnEnable()
{
	if (_m_ndPanel && _m_needsShow) _showReward();
}

void UIPopupReward::Update(float deltaTime)
{
    if (_m_isShowing && !_m_isHiding && _m_autoCloseSeconds > 0.0f) {
        _m_autoCloseRemaining -= deltaTime;
        if (_m_autoCloseRemaining <= 0.0f) hide();
    }
    _updatePanelAnim(deltaTime);
}

void UIPopupReward::LateUpdate(float deltaTime) {}

void UIPopupReward::OnDisable() {}

void UIPopupReward::OnDestroy()
{
}

void UIPopupReward::init(std::function<void()> onClose)
{
	_m_onClose = std::move(onClose);
}

void UIPopupReward::show(const std::vector<RewardItem>& rewards, float autoCloseSeconds, int titleId)
{
	if (_m_isShowing) return; // 所属UI负责缓存等待中的批次，不覆盖当前内容。
	std::vector<RewardItem> validRewards;
	for (const auto& reward : rewards) {
		if (reward.id > 0 && reward.num > 0) validRewards.push_back(reward);
	}
    if (titleId > 0 && GlobalConfig::getTitleConfig(titleId)) validRewards = {{titleId, 1}};
    else titleId = 0;
    if (validRewards.empty() && autoCloseSeconds <= 0.0f) return;
    _m_autoCloseSeconds = autoCloseSeconds;
    _m_titleRewardId = titleId;
	_m_displayRewards.assign(validRewards.begin(), validRewards.begin() + std::min(static_cast<int>(validRewards.size()), kRewardsPerPage));
	_m_rewardPages.clear();
	for (int index = kRewardsPerPage; index < static_cast<int>(validRewards.size()); index += kRewardsPerPage) {
		const int end = std::min(index + kRewardsPerPage, static_cast<int>(validRewards.size()));
		_m_rewardPages.emplace_back(validRewards.begin() + index, validRewards.begin() + end);
	}
	_m_isShowing = true;
	_m_needsShow = true;
	_node->setActive(true);
	if (_m_ndPanel && _m_needsShow) _showReward();
}

void UIPopupReward::_showReward()
{
	_m_needsShow = false;
    _m_autoCloseRemaining = _m_autoCloseSeconds;
    _m_title = _m_titleRewardId > 0 ? "称号奖励" : (_m_autoCloseSeconds > 0.0f ? "本局奖励" : "恭喜获得");

	// 复用时移到父节点末尾，保证渲染及触摸层级位于新建弹窗之上。
	if (_node->getParent()) {
		auto& siblings = _node->getParent()->getChildren();
		const auto it = std::find(siblings.begin(), siblings.end(), _node);
		if (it != siblings.end()) std::rotate(it, it + 1, siblings.end());
	}
	_node->setActive(true);
	_m_ndMask->setActive(true);
	_m_ndPanel->setActive(true);
	_m_ndCloseHint->setActive(true);
	_refreshCloseHintText();

	// 标题文字
	Boo::UIBMFontText* titleText = dynamic_cast<Boo::UIBMFontText*>(_m_ndTitle ? _m_ndTitle->getComponent("UIBMFontText") : nullptr);
	if (titleText) {
		titleText->setText(_m_title);
	}

	_refreshRewardItems();

	// panel弹出动画：当前scale -> 1.0
	_m_isHiding = false;
	_m_isAnimating = true;
	_m_animTime = 0.0f;
	if (_m_ndPanel) {
		_m_animFromScale = _m_ndPanel->getScale().getX();
	}
	_m_animToScale = 1.0f;
}

void UIPopupReward::hide()
{
	if (!_m_isShowing || _m_isHiding || _m_needsShow) return;
	_m_isHiding = true;
	_m_isAnimating = true;
	_m_animTime = 0.0f;
	// 从当前scale开始缩小
	if (_m_ndPanel) {
		_m_animFromScale = _m_ndPanel->getScale().getX();
	}
	_m_animToScale = 0.0f; // 关闭时直接缩小到0(时长不变，0.15s)
}

// =========================================================================
// 遮罩创建(统一结构：720x1600默认图+黑色半透明+点击关闭)
// =========================================================================

void UIPopupReward::_createMask()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	_m_ndMask = new Boo::Node2D("Mask");
	node->addChild(_m_ndMask);
	_m_ndMask->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndMask->setSize(720.0f, 1600.0f);
	_m_ndMask->setAnchor(0.5f, 0.5f);

	// 奖励可能叠在其他弹窗上方，提高遮罩不透明度以弱化底层弹窗。
	Boo::UISprite* maskSprite = dynamic_cast<Boo::UISprite*>(_m_ndMask->addComponent("UISprite"));
	if (maskSprite) {
		// maskSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(maskSprite, Boo::AssetBuiltinTexture::Default);
		maskSprite->setColor(0.0f, 0.0f, 0.0f, 0.85f);
	}

	// 点击遮罩任意区域关闭。
	_m_ndMask->addComponent("UIButton");
	Boo::UIButton* maskBtn = dynamic_cast<Boo::UIButton*>(_m_ndMask->getComponent("UIButton"));
	if (maskBtn) {
		maskBtn->setType(Boo::EUIButtonType::Scale);
		maskBtn->setPressedScale(1.0f, 1.0f, 1.0f); // 全屏遮罩不做按压缩放
		maskBtn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			Boo::audioManager->playSound("audios/button.mp3");
			hide();
		});
	}
}

// =========================================================================
// 面板创建(含bg/标题栏/内容区)
// =========================================================================

void UIPopupReward::_createPanel()
{
	auto* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	_m_ndPanel = new Boo::Node2D("panel");
	node->addChild(_m_ndPanel);
	_m_ndPanel->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndPanel->setSize(kPanelWidth, kBasePanelHeight);
	_m_ndPanel->setAnchor(0.5f, 0.5f);
	_m_ndPanel->setScale(0.5f, 0.5f, 0.5f);
	// 面板只拦截输入，点击内部不关闭，也不让按钮缩放干扰面板动画。
	// _m_ndPanel->addComponent("UIInputEventIntercept");

	// bg直接显示完整卷轴，尺寸统一由_layoutPanel设置。
	_m_ndBg = new Boo::Node2D("bg");
	_m_ndBg->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndBg->setAnchor(0.5f, 0.5f);
	_m_ndPanel->addChild(_m_ndBg);
	auto* background = dynamic_cast<Boo::UISprite*>(_m_ndBg->addComponent("UISprite"));
	if (background) {
		// background->setMaterial("shader/ui.mtl");
		SpriteResource::apply(background, "images/home/reward-scroll.png", true);
	}

	_m_ndTitle = new Boo::Node2D("Title");
	_m_ndTitle->setSize(420.0f, 78.0f);
	_m_ndTitle->setAnchor(0.5f, 0.5f);
	_m_ndPanel->addChild(_m_ndTitle);
	auto* title = dynamic_cast<Boo::UIBMFontText*>(_m_ndTitle->addComponent("UIBMFontText"));
	if (title) {
		// title->setMaterial("shader/ui.mtl");
		title->setBMFont("fonts/ink.fnt");
		title->setSize(62);
		title->setLineHeight(62);
		title->setColor(TextColors::Normal);
	}

	_m_ndContent = new Boo::Node2D("Content");
	_m_ndContent->setPosition(0.0f, kSingleRowContentOffsetY, 0.0f);
	_m_ndContent->setAnchor(0.5f, 0.5f);
	_m_ndPanel->addChild(_m_ndContent);

	_m_ndCloseHint = new Boo::Node2D("CloseHint");
	_m_ndCloseHint->setSize(600.0f, 42.0f);
	_m_ndCloseHint->setAnchor(0.5f, 0.5f);
	node->addChild(_m_ndCloseHint);
	auto* hintText = dynamic_cast<Boo::UIBMFontText*>(_m_ndCloseHint->addComponent("UIBMFontText"));
	if (hintText) {
		// hintText->setMaterial("shader/ui.mtl");
		hintText->setBMFont("fonts/ink.fnt");
		hintText->setSize(30);
		hintText->setLineHeight(30);
		hintText->setColor(TextColors::White);
	}
	_layoutPanel(0);
}

void UIPopupReward::_layoutPanel(int rows)
{
	const float height = kBasePanelHeight;
	_m_ndPanel->setSize(kPanelWidth, height);
	_m_ndBg->setSize(kPanelWidth, height);
	_m_ndTitle->setPosition(0.0f, height * 0.5f - kTitleTopInset, 0.0f);
	_m_ndCloseHint->setPosition(0.0f, 0.0f - height * 0.5f - 25.0f, 0.0f);
	_m_ndContent->setPosition(0.0f, rows <= 1 ? kSingleRowContentOffsetY : kTwoRowContentOffsetY, 0.0f);
	_m_ndContent->setSize(480.0f, std::max(2, rows) * kRowSpacing);
}

void UIPopupReward::_refreshCloseHintText()
{
	auto* text = dynamic_cast<Boo::UIBMFontText*>(_m_ndCloseHint ? _m_ndCloseHint->getComponent("UIBMFontText") : nullptr);
	if (!text) return;
	text->setText(_m_autoCloseSeconds > 0.0f ? "3秒后自动关闭，点击任意位置跳过" : "点击任意位置关闭");
}

void UIPopupReward::_refreshRewardItems()
{
	while (!_m_ndContent->getChildren().empty())
		_m_ndContent->getChildren().back()->destroy();

	const int count = std::min(static_cast<int>(_m_displayRewards.size()), kRewardsPerPage);
	const int rows = std::min(kMaxRewardRows, (count + kRewardsPerRow - 1) / kRewardsPerRow);
	_layoutPanel(rows);
	auto* grid = new Boo::Node2D("RewardsList");
	grid->setSize(480.0f, std::max(1, rows) * kRowSpacing);
	grid->setAnchor(0.5f, 0.5f);
	_m_ndContent->addChild(grid);
    if (count == 0) {
        auto* label = new Boo::Node2D("EmptyReward");
        label->setSize(420.0f, 64.0f);
        label->setAnchor(0.5f, 0.5f);
        grid->addChild(label);
        if (auto* text = dynamic_cast<Boo::UIBMFontText*>(label->addComponent("UIBMFontText"))) {
            text->setBMFont("fonts/ink.fnt");
            text->setSize(30);
            text->setColor(TextColors::Normal);
            text->setText("本局未获得奖励");
        }
        return;
    }

	// 单行按实际数量居中；多行固定四列，末行保留空位，与第一行对齐。
	const int columns = rows <= 1 ? count : kRewardsPerRow;
	const float firstItemX = -(columns - 1) * kColumnSpacing * 0.5f;
	for (int i = 0; i < count; ++i) {
		auto* item = _createRewardItem(i);
		item->setPosition(firstItemX + (i % kRewardsPerRow) * kColumnSpacing,
			((rows - 1) * 0.5f - i / kRewardsPerRow) * kRowSpacing, 0.0f);
		grid->addChild(item);
		_bindRewardItem(item, i);
	}
}

Boo::Node2D* UIPopupReward::_createRewardItem(int index)
{
	auto* item = new Boo::Node2D("RewardItem" + std::to_string(index));
	item->setSize(108.0f, 116.0f);
	item->setAnchor(0.5f, 0.5f);
	auto* icon = new Boo::Node2D("Icon");
	icon->setPosition(0.0f, 16.0f, 0.0f);
	icon->setSize(80.0f, 80.0f);
	icon->setAnchor(0.5f, 0.5f);
	item->addChild(icon);
	icon->addComponent("UISprite");
	auto* label = new Boo::Node2D("Text");
	label->setPosition(0.0f, -44.0f, 0.0f);
	label->setSize(_m_titleRewardId > 0 ? 360.0f : 116.0f, 36.0f);
	label->setAnchor(0.5f, 0.5f);
	item->addChild(label);
	label->addComponent("UIBMFontText");
	return item;
}

void UIPopupReward::_bindRewardItem(Boo::Node2D* item, int index)
{
	if (index < 0 || index >= static_cast<int>(_m_displayRewards.size())) return;
	const RewardItem& reward = _m_displayRewards[index];
	std::string name = "物品" + std::to_string(reward.id);
	std::string icon;
    if (const auto* title = _m_titleRewardId > 0 ? GlobalConfig::getTitleConfig(_m_titleRewardId) : nullptr) {
        name = title->name;
        icon = title->borderRes;
    } else if (const auto* base = GlobalConfig::getBaseRewardConfig(reward.id)) {
		name = base->name;
		icon = base->icon;
	} else if (const auto* role = GlobalConfig::getCombatPlayerConfig(reward.id)) {
		name = role->name;
		icon = role->icon;
	} else if (const auto* buff = GlobalConfig::getBuffConfig(reward.id)) {
		name = buff->name;
		icon = buff->icon;
	} else if (const auto* skill = GlobalConfig::getSkillTableConfig(reward.id)) {
		name = skill->name;
		icon = skill->icon;
	} else if (const auto* weapon = GlobalConfig::getWeaponConfig(reward.id)) {
		name = "武器";
		icon = weapon->frameIdleRes;
	}
	auto* row = item;
	auto* sprite = dynamic_cast<Boo::UISprite*>(row->getChildByName("Icon")->getComponent("UISprite"));
	if (sprite) {
		// sprite->setMaterial("shader/ui.mtl");
		if (icon.empty()) {
			SpriteResource::apply(sprite, Boo::AssetBuiltinTexture::Default); // 无路径用内置默认图
		} else {
			SpriteResource::apply(sprite, icon, true); // 图标非预载，异步加载
		}
	}
	auto* text = dynamic_cast<Boo::UIBMFontText*>(row->getChildByName("Text")->getComponent("UIBMFontText"));
	if (text) {
		// text->setMaterial("shader/ui.mtl");
		text->setBMFont("fonts/ink.fnt");
		text->setSize(30);
		text->setLineHeight(30);
		text->setColor(TextColors::Normal);
		text->setText(_m_titleRewardId > 0 ? name + "（已装备）" : name + "x" + std::to_string(reward.num));
	}
}

// =========================================================================
// panel动画：show 当前->1.0，hide 当前->0(结束后隐藏节点)
// =========================================================================

void UIPopupReward::_updatePanelAnim(float deltaTime)
{
	if (!_m_isAnimating || !_m_ndPanel) return;

	_m_animTime += deltaTime;
	_m_animDuration = _m_isHiding ? 0.15f : 0.40f;
	float t = _m_animTime / _m_animDuration;
	if (t < 0.0f) t = 0.0f;
	if (t >= 1.0f) {
		t = 1.0f;
		_m_isAnimating = false;
	}

	const auto smoothStep = [](float value) {
		return value * value * (3.0f - 2.0f * value);
	};
	float scale;
	if (_m_isHiding) {
		// 关闭：匀速缩小到0。原smoothstep缓出在尾段急剧减速(速度→0)，
		// 会在目标尺度附近"滞留"几帧再消失，视觉上像卡顿一下
		scale = _m_animFromScale + (_m_animToScale - _m_animFromScale) * t;
	} else if (t < 0.48f) {
		// 先放大到最终大小的106%。
		scale = _m_animFromScale + (_m_animToScale * 1.06f - _m_animFromScale) * smoothStep(t / 0.48f);
	} else if (t < 0.76f) {
		// 轻微回缩到98%。
		scale = _m_animToScale * (1.06f - 0.08f * smoothStep((t - 0.48f) / 0.28f));
	} else {
		// 回到最终大小。
		scale = _m_animToScale * (0.98f + 0.02f * smoothStep((t - 0.76f) / 0.24f));
	}
	_m_ndPanel->setScale(scale, scale, scale);

	// 关闭动画结束，隐藏节点(不销毁，下次show直接复用)
	if (t >= 1.0f && _m_isHiding) {
		_m_isHiding = false;
		if (!_m_rewardPages.empty()) {
			_m_displayRewards = std::move(_m_rewardPages.front());
			_m_rewardPages.pop_front();
			_showReward();
			return;
		}
		_m_isShowing = false;
		_m_ndMask->setActive(false);
		_m_ndPanel->setActive(false);
		_m_ndCloseHint->setActive(false);
		_node->setActive(false);
		// init监听保留供复用；通知所属UI取下一批。回调后不再访问本组件。
		auto onClose = _m_onClose;
		if (onClose) onClose();
	}
}
