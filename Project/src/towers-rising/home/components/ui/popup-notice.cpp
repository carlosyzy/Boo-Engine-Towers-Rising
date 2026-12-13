#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "popup-notice.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include "core/components/ui/ui-input-event-intercept.h"

PopupNotice::PopupNotice(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_title("")
	, _m_content("")
	, _m_ndMask(nullptr)
	, _m_ndPanel(nullptr)
	, _m_ndBg(nullptr)
	, _m_ndContent(nullptr)
	, _m_ndTitleBar(nullptr)
	, _m_ndTitle(nullptr)
	, _m_ndClose(nullptr)
	, _m_ndMsg(nullptr)
	, _m_ndAcknowledge(nullptr)
	, _m_isAnimating(false)
	, _m_isHiding(false)
	, _m_animTime(0.0f)
	, _m_animDuration(0.15f)
	, _m_animFromScale(0.5f)
	, _m_animToScale(1.0f)
{
}

PopupNotice::~PopupNotice() {}

void PopupNotice::OnAwake()
{
	_createMask();
	_createPanel();
	// 不播动画，首次show时弹出
}

void PopupNotice::OnEnable() {}

void PopupNotice::Update(float deltaTime)
{
	_updatePanelAnim(deltaTime);
}

void PopupNotice::LateUpdate(float deltaTime) {}

void PopupNotice::OnDisable() {}

void PopupNotice::OnDestroy()
{
}

void PopupNotice::show(const std::string& title, const std::string& content)
{
	_m_title = title;
	_m_content = content;

	// 标题文字
	Boo::UIBMFontText* titleText = dynamic_cast<Boo::UIBMFontText*>(_m_ndTitle ? _m_ndTitle->getComponent("UIBMFontText") : nullptr);
	if (titleText) {
		titleText->setText(title);
	}

	// 公告信息文本
	Boo::UIBMFontText* msgText = dynamic_cast<Boo::UIBMFontText*>(_m_ndMsg ? _m_ndMsg->getComponent("UIBMFontText") : nullptr);
	if (msgText) {
		msgText->setText(content);
	}

	// 激活节点(已激活无操作)，mask直接显示
	if (_node) {
		_node->setActive(true);
	}

	// panel弹出动画：当前scale -> 1.0
	_m_isHiding = false;
	_m_isAnimating = true;
	_m_animTime = 0.0f;
	if (_m_ndPanel) {
		_m_animFromScale = _m_ndPanel->getScale().getX();
	}
	_m_animToScale = 1.0f;
}

void PopupNotice::hide()
{
	if (_m_isHiding) return;
	_m_isHiding = true;
	_m_isAnimating = true;
	_m_animTime = 0.0f;
	// 从当前scale开始缩小
	if (_m_ndPanel) {
		_m_animFromScale = _m_ndPanel->getScale().getX();
	}
	_m_animToScale = 0.5f;
}

// =========================================================================
// 遮罩创建(统一结构：720x1280默认图+黑色半透明+点击关闭+拦截)
// =========================================================================

void PopupNotice::_createMask()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	_m_ndMask = new Boo::Node2D("Mask");
	node->addChild(_m_ndMask);
	_m_ndMask->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndMask->setSize(720.0f, 1600.0f);
	_m_ndMask->setAnchor(0.5f, 0.5f);

	// 默认图，黑色半透明
	Boo::UISprite* maskSprite = dynamic_cast<Boo::UISprite*>(_m_ndMask->addComponent("UISprite"));
	if (maskSprite) {
		// maskSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(maskSprite, Boo::AssetBuiltinTexture::Default);
		maskSprite->setColor(0.0f, 0.0f, 0.0f, 0.85f);
	}

	// 点击遮罩关闭(拦截参数true，阻止穿透)
	_m_ndMask->addComponent("UIButton");
	Boo::UIButton* maskBtn = dynamic_cast<Boo::UIButton*>(_m_ndMask->getComponent("UIButton"));
	maskBtn->setType(Boo::EUIButtonType::Scale);
	if (maskBtn) {
		maskBtn->setPressedScale(1.0f, 1.0f, 1.0f); // 全屏遮罩不做按压缩放
		maskBtn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			Boo::audioManager->playSound("audios/button.mp3");
			hide();
		});
	}
}

// =========================================================================
// 面板创建(含bg/标题栏/关闭按钮/内容区)
// =========================================================================

void PopupNotice::_createPanel()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// panel是面板本体：尺寸=底板尺寸(缩放动画以面板中心对称)
	_m_ndPanel = new Boo::Node2D("panel");
	node->addChild(_m_ndPanel);
	_m_ndPanel->setPosition(3.0f, -35.0f, 0.0f);
	_m_ndPanel->setSize(570.0f, 660.0f);
	_m_ndPanel->setAnchor(0.5f, 0.5f);
	_m_ndPanel->setScale(0.5f, 0.5f, 0.5f); // 初始0.5，show时弹出

	// 点击面板区域不触发后面的事件
	_m_ndPanel->addComponent("UIInputEventIntercept");

	// bg：panel第一个子节点，底板(公告底板图，尺寸=图片像素)
	_m_ndBg = new Boo::Node2D("bg");
	_m_ndPanel->addChild(_m_ndBg);
	_m_ndBg->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndBg->setSize(570.0f, 660.0f);
	_m_ndBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite* bgSprite = dynamic_cast<Boo::UISprite*>(_m_ndBg->addComponent("UISprite"));
	if (bgSprite) {
		// bgSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(bgSprite, "images/home/popup-panel-0.png", true);
	}

	// TitleBar：panel第二个子节点，标题栏容器(panel内顶部，子节点为标题线+标题文字)
	_m_ndTitleBar = new Boo::Node2D("TitleBar");
	_m_ndPanel->addChild(_m_ndTitleBar);
	_m_ndTitleBar->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndTitleBar->setSize(449.0f, 2.0f);
	_m_ndTitleBar->setAnchor(0.5f, 0.5f);

	// TitleBar内bg：标题线(标题下方装饰细线)
	Boo::Node2D* titleBarBg = new Boo::Node2D("bg");
	_m_ndTitleBar->addChild(titleBarBg);
	titleBarBg->setPosition(0.5f, 203.0f, 0.0f);
	titleBarBg->setSize(449.0f, 2.0f);
	titleBarBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite* titleBarSprite = dynamic_cast<Boo::UISprite*>(titleBarBg->addComponent("UISprite"));
	if (titleBarSprite) {
		// titleBarSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(titleBarSprite, "images/home/popup-title-line-0.png", true);
	}

	// Title：标题文字(黑色，show中设置文本)
	_m_ndTitle = new Boo::Node2D("Title");
	_m_ndTitleBar->addChild(_m_ndTitle);
	_m_ndTitle->setPosition(0.5f, 233.0f, 0.0f);
	_m_ndTitle->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* titleText = dynamic_cast<Boo::UIBMFontText*>(_m_ndTitle->addComponent("UIBMFontText"));
	if (titleText) {
		// titleText->setMaterial("shader/ui.mtl");
		titleText->setBMFont("fonts/ink.fnt");
		titleText->setSize(76);
		titleText->setLineHeight(76);
		titleText->setColor(TextColors::Normal);
	}

	// Content：panel第三个子节点，内容区容器(所有内容挂此节点下，子节点坐标=panel局部坐标)
	_m_ndContent = new Boo::Node2D("Content");
	_m_ndPanel->addChild(_m_ndContent);
	_m_ndContent->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndContent->setSize(570.0f, 660.0f);
	_m_ndContent->setAnchor(0.5f, 0.5f);

	// Msg：公告信息文本(黑色，show中设置文本，支持\n多行)
	_m_ndMsg = new Boo::Node2D("Msg");
	_m_ndContent->addChild(_m_ndMsg);
	_m_ndMsg->setPosition(14.0f, 0.5f, 0.0f);
	_m_ndMsg->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* msgText = dynamic_cast<Boo::UIBMFontText*>(_m_ndMsg->addComponent("UIBMFontText"));
	if (msgText) {
		// msgText->setMaterial("shader/ui.mtl");
		msgText->setBMFont("fonts/ink.fnt");
		msgText->setSize(55);
		msgText->setLineHeight(55);
		msgText->setColor(TextColors::Normal);
	}

	// Acknowledge："我知道了"按钮(挂Content下，点击关闭弹窗)
	_m_ndAcknowledge = new Boo::Node2D("Acknowledge");
	_m_ndContent->addChild(_m_ndAcknowledge);
	_m_ndAcknowledge->setPosition(2.5f, -204.5f, 0.0f);
	_m_ndAcknowledge->setSize(289.0f, 83.0f);
	_m_ndAcknowledge->setAnchor(0.5f, 0.5f);
	Boo::UISprite* ackSprite = dynamic_cast<Boo::UISprite*>(_m_ndAcknowledge->addComponent("UISprite"));
	if (ackSprite) {
		// ackSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(ackSprite, "images/home/home-atlas.atlas#BtnClick.png", true);
	}
	_m_ndAcknowledge->addComponent("UIButton");
	Boo::UIButton* ackBtn = dynamic_cast<Boo::UIButton*>(_m_ndAcknowledge->getComponent("UIButton"));
	ackBtn->setType(Boo::EUIButtonType::Scale);
	if (ackBtn) {
		ackBtn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			Boo::audioManager->playSound("audios/button.mp3");
			hide();
		});
	}

	// AcknowledgeText：按钮文字"我知道了"
	Boo::Node2D* ackTextNode = new Boo::Node2D("AcknowledgeText");
	_m_ndAcknowledge->addChild(ackTextNode);
	ackTextNode->setPosition(0.0f, -2.0f, 0.0f);
	ackTextNode->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* ackText = dynamic_cast<Boo::UIBMFontText*>(ackTextNode->addComponent("UIBMFontText"));
	if (ackText) {
		// ackText->setMaterial("shader/ui.mtl");
		ackText->setBMFont("fonts/ink.fnt");
		ackText->setSize(55);
		ackText->setLineHeight(55);
		ackText->setColor(TextColors::White);
		ackText->setText("我知道了");
	}
}

// =========================================================================
// panel动画：show 当前->1.0，hide 当前->0.5(结束后隐藏节点)
// =========================================================================

void PopupNotice::_updatePanelAnim(float deltaTime)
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
		scale = _m_animFromScale + (_m_animToScale - _m_animFromScale) * smoothStep(t);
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
		if (_node) {
			_node->setActive(false);
		}
	}
}
