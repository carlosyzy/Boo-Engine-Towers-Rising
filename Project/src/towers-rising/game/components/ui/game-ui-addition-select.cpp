#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "game-ui-addition-select.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include "game-ui-addition-select-item.h"
#include "../../../global/global-config.h"
#include "../game-mgr.h"
#include <random>
#include <vector>

UIGameAdditionSelect::UIGameAdditionSelect(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_ndMask(nullptr)
	, _m_ndPanel(nullptr)
	, _m_ndBtnConfirm(nullptr)
	, _m_titleText(nullptr)
	, _m_confirmed(false)
	, _m_waitScroll(false)
	, _m_selectedIdx(0)
{
}

UIGameAdditionSelect::~UIGameAdditionSelect() {}

void UIGameAdditionSelect::OnAwake()
{
	_createNodes();
}

void UIGameAdditionSelect::OnEnable() {}

void UIGameAdditionSelect::Update(float deltaTime)
{
	if (!GameMgr::applyBattleTime(deltaTime)) return;
	// 等待全部卡片滚动结束(含错峰启动延迟)：期间无选中态/描述/确认按钮；
	// 全部结束后默认选中第一张(不放大)、显示确认按钮
	if (_m_waitScroll) {
		bool allDone = true;
		for (size_t i = 0; i < _m_items.size(); i++) {
			if (_m_items[i] && _m_items[i]->isScrolling()) {
				allDone = false;
				break;
			}
		}
		if (allDone) {
			_m_waitScroll = false;
			_m_selectedIdx = 0;
			if (!_m_items.empty() && _m_items[0]) {
				_m_items[0]->setSelected(true, false);
			}
			if (_m_ndBtnConfirm) {
				_m_ndBtnConfirm->setActive(true);
			}
		}
	}
	// 确认点击在按钮回调中只做标记，此处统一消费：
	// 取选中项id，销毁界面后调用一次确认回调
	if (_m_confirmed) {
		_m_confirmed = false;
		int selectedId = 0;
		if (_m_selectedIdx >= 0 && _m_selectedIdx < (int)_m_items.size()
		    && _m_items[_m_selectedIdx]) {
			selectedId = _m_items[_m_selectedIdx]->getOptionId();
		}
		std::function<void(int)> callback = _m_onConfirm;
		_m_onConfirm = nullptr;
		if (Boo::Node* nd = getNode()) {
			nd->destroy();
		}
		if (callback) {
			callback(selectedId);
		}
	}
}

void UIGameAdditionSelect::LateUpdate(float deltaTime) {}

void UIGameAdditionSelect::OnDisable() {}

void UIGameAdditionSelect::OnDestroy()
{
}

// 设置选项数据并创建选项卡片(addComponent后调用，OnAwake已建好基础节点)
void UIGameAdditionSelect::setOptions(const std::vector<int>& optionIds)
{
    _m_optionIds = optionIds;
    if (_m_titleText) _m_titleText->setText("等级提升");
    _createOptionCards();
    _m_waitScroll = true;
}

// =========================================================================
// 节点创建
// =========================================================================

void UIGameAdditionSelect::_createNodes()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// 与本局 Buff 共用 9:20 水墨宣纸背景和 65% 不透明度。
	_m_ndMask = new Boo::Node2D("Mask");
	_m_ndMask->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndMask->setSize(720.0f, 1600.0f);
	_m_ndMask->setAnchor(0.5f, 0.5f);
	node->addChild(_m_ndMask);
	Boo::UISprite* maskSprite = dynamic_cast<Boo::UISprite*>(_m_ndMask->addComponent("UISprite"));
	if (maskSprite) {
		// maskSprite->setMaterial("shader/ui.mtl");
		maskSprite->setSizeMode(Boo::ESizeMode::Custom);
        maskSprite->setTexture("images/game/buff-a-paper-veil.png");
		maskSprite->setColor(1.0f, 1.0f, 1.0f, 0.65f);
	}

	// Panel：透明内容容器，独立宣纸卡片，不绘制整体底板
	_m_ndPanel = new Boo::Node2D("Panel");
	_m_ndPanel->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndPanel->setSize(660.0f, 850.0f);
	_m_ndPanel->setAnchor(0.5f, 0.5f);
	node->addChild(_m_ndPanel);

	// 标题：选择加成
	Boo::Node2D* titleNode = new Boo::Node2D("Title");
	titleNode->setPosition(0.0f, 340.0f, 0.0f);
	titleNode->setSize(620.0f, 110.0f);
	titleNode->setAnchor(0.5f, 0.5f);
	_m_ndPanel->addChild(titleNode);
	Boo::UIBMFontText* titleText = dynamic_cast<Boo::UIBMFontText*>(titleNode->addComponent("UIBMFontText"));
	if (titleText) {
		// titleText->setMaterial("shader/ui.mtl");
		titleText->setBMFont("fonts/ink.fnt");
		titleText->setSize(96);
		titleText->setLineHeight(102);
		titleText->setColor(TextColors::Normal);  // 深红色
		titleText->setText("等级提升"); // 加成面板统一标题
		_m_titleText = titleText;
	}

    auto* subtitleNode = new Boo::Node2D("Subtitle");
    subtitleNode->setPosition(0, 250, 0);
    subtitleNode->setSize(360, 56);
    subtitleNode->setAnchor(0.5f, 0.5f);
    _m_ndPanel->addChild(subtitleNode);
    auto* subtitle = dynamic_cast<Boo::UIBMFontText*>(subtitleNode->addComponent("UIBMFontText"));
    if (subtitle) {
        subtitle->setBMFont("fonts/ink.fnt");
        subtitle->setSize(40);
        subtitle->setColor(TextColors::Normal);
        subtitle->setText("选择一项加成");
    }

    // Reuse complete cinnabar brush ornaments from the approved Buff layout.
    for (int side : {-1, 1}) {
        auto* line = new Boo::Node2D(side < 0 ? "SubtitleLeft" : "SubtitleRight");
        line->setPosition(side * 250.0f, 250, 0);
        line->setSize(85, 14);
        line->setAnchor(0.5f, 0.5f);
        _m_ndPanel->addChild(line);
        auto* sprite = dynamic_cast<Boo::UISprite*>(line->addComponent("UISprite"));
        if (sprite) {
            sprite->setSizeMode(Boo::ESizeMode::Custom);
            SpriteResource::apply(sprite, "images/game/game-atlas.atlas#buff-a-ornament.png");
        }
    }

	// BtnConfirm：确认按钮(图片自带"确认选择"文字，panel内底部，图片尺寸280x73)
	_m_ndBtnConfirm = new Boo::Node2D("BtnConfirm");
	_m_ndBtnConfirm->setPosition(0.0f, -390.0f, 0.0f);
	_m_ndBtnConfirm->setSize(360.0f, 88.0f);
	_m_ndBtnConfirm->setAnchor(0.5f, 0.5f);
	_m_ndPanel->addChild(_m_ndBtnConfirm);
	Boo::UISprite* btnSprite = dynamic_cast<Boo::UISprite*>(_m_ndBtnConfirm->addComponent("UISprite"));
	if (btnSprite) {
		// btnSprite->setMaterial("shader/ui.mtl");
		btnSprite->setSizeMode(Boo::ESizeMode::Custom);
        btnSprite->setAtlasFrame("images/home/home-atlas.atlas", "BtnClick.png");
	}
    auto* confirmTextNode = new Boo::Node2D("Text");
    confirmTextNode->setPosition(0, 0, 0);
    confirmTextNode->setSize(320, 60);
    confirmTextNode->setAnchor(0.5f, 0.5f);
    _m_ndBtnConfirm->addChild(confirmTextNode);
    auto* confirmText = dynamic_cast<Boo::UIBMFontText*>(confirmTextNode->addComponent("UIBMFontText"));
    if (confirmText) {
        confirmText->setBMFont("fonts/ink.fnt");
        confirmText->setSize(50);
        // Match the glyph bounds to the line box so the visible text is centered.
        confirmText->setLineHeight(54);
        confirmText->setColor(TextColors::White);
        confirmText->setText("确认选择");
    }

	_m_ndBtnConfirm->addComponent("BattleButton");
	if (auto* uiButton = dynamic_cast<Boo::UIButton*>(_m_ndBtnConfirm->getComponent("BattleButton")))
		uiButton->setType(Boo::EUIButtonType::Scale);
	// 滚动演出期间隐藏确认按钮，全部滚动结束后在Update中显示
	_m_ndBtnConfirm->setActive(false);

	// 按钮点击：标记确认(Update中统一触发回调并销毁)
	Boo::UIButton* btn = dynamic_cast<Boo::UIButton*>(_m_ndBtnConfirm->getComponent("BattleButton"));
	if (btn) {
		btn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			Boo::audioManager->playSound("audios/button.mp3");
			_onConfirmClick();
		});
	}
}

// 创建选项卡片(依赖选项数据，setOptions时调用)：
// 卡片底板图123x300，间隔150水平居中排布，绑定卡片组件(图标滚动+名字+点击)
void UIGameAdditionSelect::_createOptionCards()
{
	if (!_m_ndPanel) return;

	// 三张卡片按208px间隔居中，保留选中反馈空间。
	static const float kOptionSpacing = 218.0f;

	_m_items.clear();
	int optionCount = (int)_m_optionIds.size();
	if (optionCount > 3) optionCount = 3;
	float startX = -(optionCount - 1) * kOptionSpacing * 0.5f;
	for (int i = 0; i < optionCount; i++) {
		Boo::Node2D* optionNode = new Boo::Node2D("Option" + std::to_string(i));
		optionNode->setPosition(startX + i * kOptionSpacing, -10.0f, 0.0f);
		// 独立宣纸卡片，动态文字与图标由组件显示。
		optionNode->setSize(200.0f, 460.0f);
		optionNode->setAnchor(0.5f, 0.5f);
		_m_ndPanel->addChild(optionNode);
		Boo::UISprite* optionSprite = dynamic_cast<Boo::UISprite*>(optionNode->addComponent("UISprite"));
		if (optionSprite) {
			// optionSprite->setMaterial("shader/ui.mtl");
			// 共用无文字宣纸底图。
			optionSprite->setSizeMode(Boo::ESizeMode::Custom);
            SpriteResource::apply(optionSprite, "images/game/game-atlas.atlas#addition-a-card.png");
		}

		// 选项卡片组件：持有选项数据，每张卡有独立的三项滚动候选
		UIGameAdditionSelectItem* item = dynamic_cast<UIGameAdditionSelectItem*>(
			optionNode->addComponent("UIGameAdditionSelectItem"));
		if (item) {
			// cardIndex=卡片序号：错峰启动延迟(左卡先滚先停，右卡最后停)
			static std::mt19937 random(std::random_device{}());
			item->setData(_m_optionIds[i], GameMgr::rollAdditionIcons(_m_optionIds[i], random), i);
			// 点击卡片切换选中(单选)
			item->setOnClick([this](UIGameAdditionSelectItem* clicked) {
				_selectItem(clicked);
			});
			_m_items.push_back(item);
		}
	}
}

// 单选：取消其他卡片选中态，选中目标卡片(放大反馈)
void UIGameAdditionSelect::_selectItem(UIGameAdditionSelectItem* item)
{
    if (_m_waitScroll || _m_confirmed) return;
	for (int i = 0; i < (int)_m_items.size(); i++) {
		if (!_m_items[i]) continue;
		if (_m_items[i] == item) {
			_m_items[i]->setSelected(true);
			_m_selectedIdx = i;
		} else {
			_m_items[i]->setSelected(false);
		}
	}
}

// 确认按钮点击：仅标记，Update中触发回调并销毁(避免按钮回调内销毁节点)
void UIGameAdditionSelect::_onConfirmClick()
{
    if (_m_waitScroll || _m_items.empty() || _m_confirmed) return;
	_m_confirmed = true;
}
