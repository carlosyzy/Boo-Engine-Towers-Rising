#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "popup-setting.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include "core/components/ui/ui-input-event-intercept.h"
#include "../../../global/global-data.h"
#include "../../../towers-rising.h"

bool PopupSetting::isBgmOn() { return GlobalData::isBgmOn(); }
bool PopupSetting::isSfxOn() { return GlobalData::isSfxOn(); }

PopupSetting::PopupSetting(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_ndMask(nullptr)
	, _m_ndPanel(nullptr)
	, _m_ndBg(nullptr)
	, _m_ndContent(nullptr)
	, _m_ndTitleBar(nullptr)
	, _m_ndTitle(nullptr)
	, _m_ndClose(nullptr)
	, _m_ndRowBgm(nullptr)
	, _m_ndRowSfx(nullptr)
	, _m_ndRowClear(nullptr)
	, _m_ndConfirm(nullptr)
	, _m_isAnimating(false)
	, _m_isHiding(false)
	, _m_animTime(0.0f)
	, _m_animDuration(0.15f)
	, _m_animFromScale(0.5f)
	, _m_animToScale(1.0f)
{
}

PopupSetting::~PopupSetting() {}

void PopupSetting::OnAwake()
{
	_createMask();
	_createPanel();
	// 不播动画，首次show时弹出
}

void PopupSetting::OnEnable() {}

void PopupSetting::Update(float deltaTime)
{
	_updatePanelAnim(deltaTime);
}

void PopupSetting::LateUpdate(float deltaTime) {}

void PopupSetting::OnDisable() {}

void PopupSetting::OnDestroy()
{
}

void PopupSetting::show()
{
	// 激活节点(已激活无操作)，mask直接显示
	if (_node) {
		_node->setActive(true);
	}
	if (_m_ndRowBgm) {
		_refreshToggle(dynamic_cast<Boo::Node2D*>(_m_ndRowBgm->getChildByName("BtnToggle")), isBgmOn());
	}
	if (_m_ndRowSfx) {
		_refreshToggle(dynamic_cast<Boo::Node2D*>(_m_ndRowSfx->getChildByName("BtnToggle")), isSfxOn());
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

void PopupSetting::hide()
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

void PopupSetting::_createMask()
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
// 面板创建(含bg/标题栏/关闭按钮/三个设置行)
// =========================================================================

void PopupSetting::_createPanel()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// panel是面板本体：尺寸=底板尺寸(缩放动画以面板中心对称)
	_m_ndPanel = new Boo::Node2D("panel");
	node->addChild(_m_ndPanel);
	_m_ndPanel->setPosition(4.5f, -35.0f, 0.0f);
	_m_ndPanel->setSize(573.0f, 660.0f);
	_m_ndPanel->setAnchor(0.5f, 0.5f);
	_m_ndPanel->setScale(0.5f, 0.5f, 0.5f); // 初始0.5，show时弹出

	// 点击面板区域不触发后面的事件
	_m_ndPanel->addComponent("UIInputEventIntercept");

	// bg：panel第一个子节点，底板(设置底板图，尺寸=图片像素)
	_m_ndBg = new Boo::Node2D("bg");
	_m_ndPanel->addChild(_m_ndBg);
	_m_ndBg->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndBg->setSize(573.0f, 660.0f);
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
	_m_ndTitleBar->setSize(453.0f, 2.0f);
	_m_ndTitleBar->setAnchor(0.5f, 0.5f);

	// TitleBar内bg：标题线(标题下方装饰细线)
	Boo::Node2D* titleBarBg = new Boo::Node2D("bg");
	_m_ndTitleBar->addChild(titleBarBg);
	titleBarBg->setPosition(0.0f, 203.0f, 0.0f);
	titleBarBg->setSize(453.0f, 2.0f);
	titleBarBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite* titleBarSprite = dynamic_cast<Boo::UISprite*>(titleBarBg->addComponent("UISprite"));
	if (titleBarSprite) {
		// titleBarSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(titleBarSprite, "images/home/popup-title-line-0.png", true);
	}

	// Title：标题文字"设置"(黑色)
	_m_ndTitle = new Boo::Node2D("Title");
	_m_ndTitleBar->addChild(_m_ndTitle);
	_m_ndTitle->setPosition(0.0f, 233.0f, 0.0f);
	_m_ndTitle->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* titleText = dynamic_cast<Boo::UIBMFontText*>(_m_ndTitle->addComponent("UIBMFontText"));
	if (titleText) {
		// titleText->setMaterial("shader/ui.mtl");
		titleText->setBMFont("fonts/ink.fnt");
		titleText->setSize(76);
		titleText->setLineHeight(76);
		titleText->setColor(TextColors::Normal);
		titleText->setText("设置");
	}

	// Content：panel第三个子节点，内容区容器(所有内容挂此节点下，子节点坐标=panel局部坐标)
	_m_ndContent = new Boo::Node2D("Content");
	_m_ndPanel->addChild(_m_ndContent);
	_m_ndContent->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndContent->setSize(573.0f, 660.0f);
	_m_ndContent->setAnchor(0.5f, 0.5f);

	// BtnClose：关闭按钮(BtnClose.png圆底红X图，中心点位于弹窗panel右上角)
	_m_ndClose = new Boo::Node2D("BtnClose");
	_m_ndPanel->addChild(_m_ndClose);
	_m_ndClose->setPosition(236.5f, 280.0f, 0.0f);
	_m_ndClose->setSize(54.0f, 54.0f);
	_m_ndClose->setAnchor(0.5f, 0.5f);
	Boo::UISprite* closeSprite = dynamic_cast<Boo::UISprite*>(_m_ndClose->addComponent("UISprite"));
	if (closeSprite) {
		// closeSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(closeSprite, "images/home/home-atlas.atlas#BtnClose.png", true);
	}
	Boo::Node2D* closeTextNode = new Boo::Node2D("Text");
	closeTextNode->setPosition(0.0f, 0.0f, 0.0f);
	closeTextNode->setSize(40.0f, 40.0f);
	closeTextNode->setAnchor(0.5f, 0.5f);
	_m_ndClose->addChild(closeTextNode);
	Boo::UIBMFontText* closeText = dynamic_cast<Boo::UIBMFontText*>(closeTextNode->addComponent("UIBMFontText"));
	if (closeText) {
		// closeText->setMaterial("shader/ui.mtl");
		closeText->setBMFont("fonts/ink.fnt");
		closeText->setSize(33);
		closeText->setLineHeight(33);
		closeText->setColor(TextColors::Normal);
		closeText->setText("X");
	}
	closeTextNode->setActive(false); // X已内含在关闭按钮图中
	_m_ndClose->addComponent("UIButton");
	Boo::UIButton* closeBtn = dynamic_cast<Boo::UIButton*>(_m_ndClose->getComponent("UIButton"));
	closeBtn->setType(Boo::EUIButtonType::Scale);
	if (closeBtn) {
		closeBtn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			Boo::audioManager->playSound("audios/button.mp3");
			hide();
		});
	}

	// 三个设置行(行底图popup-row.png 473x95，行中心x=10，y=95.5/-6.5/-105.5，挂Content下)
	_m_ndRowBgm = new Boo::Node2D("RowBgm");
	_createRow(_m_ndRowBgm, "RowBgm", 95.5f, "背景音效");

	_m_ndRowSfx = new Boo::Node2D("RowSfx");
	_createRow(_m_ndRowSfx, "RowSfx", -6.5f, "音效");

	_m_ndRowClear = new Boo::Node2D("RowClear");
	_createRow(_m_ndRowClear, "RowClear", -105.5f, "清除缓存");

	// RowClear 的操作按钮替换为"清理"按钮(清理按钮图+文字)
	Boo::Node2D* clearNode = dynamic_cast<Boo::Node2D*>(_m_ndRowClear->getChildByName("BtnToggle"));
	if (clearNode) {
		clearNode->setName("BtnClear");
		clearNode->setPosition(130.0f, -8.0f, 0.0f);
		clearNode->setSize(93.0f, 49.0f);
		Boo::UISprite* clearSprite = dynamic_cast<Boo::UISprite*>(clearNode->getComponent("UISprite"));
		if (clearSprite) {
			SpriteResource::apply(clearSprite, "images/home/home-atlas.atlas#popup-btn-clear.png", true);
		}
		Boo::Node2D* clearTextNode = dynamic_cast<Boo::Node2D*>(clearNode->getChildByName("Text"));
		if (clearTextNode) {
			clearTextNode->setPosition(1.0f, -1.5f, 0.0f);
			Boo::UIBMFontText* clearText = dynamic_cast<Boo::UIBMFontText*>(clearTextNode->getComponent("UIBMFontText"));
			if (clearText) {
				clearText->setText("清理");
                clearText->setColor(TextColors::White);
			}
		}
	}

	// 背景音效开关：点击切换开关状态
	Boo::Node2D* bgmToggle = dynamic_cast<Boo::Node2D*>(_m_ndRowBgm->getChildByName("BtnToggle"));
	Boo::UIButton* bgmBtn = dynamic_cast<Boo::UIButton*>(bgmToggle ? bgmToggle->getComponent("UIButton") : nullptr);
	if (bgmBtn) {
		bgmBtn->setOnClickListener([this, bgmToggle](Boo::FNodeTouchEvent& event) {
			Boo::audioManager->playSound("audios/button.mp3");
			GlobalData::setBgmOn(!isBgmOn());
			LOGI("[TowersRising:PopupSetting]::bgm toggle -> %s", isBgmOn() ? "on" : "off");
			_refreshToggle(bgmToggle, isBgmOn());
		});
		_refreshToggle(bgmToggle, isBgmOn());
	}

	// 音效开关：点击切换开关状态
	Boo::Node2D* sfxToggle = dynamic_cast<Boo::Node2D*>(_m_ndRowSfx->getChildByName("BtnToggle"));
	Boo::UIButton* sfxBtn = dynamic_cast<Boo::UIButton*>(sfxToggle ? sfxToggle->getComponent("UIButton") : nullptr);
	if (sfxBtn) {
		sfxBtn->setOnClickListener([this, sfxToggle](Boo::FNodeTouchEvent& event) {
			Boo::audioManager->playSound("audios/button.mp3");
			GlobalData::setSfxOn(!isSfxOn());
			LOGI("[TowersRising:PopupSetting]::sfx toggle -> %s", isSfxOn() ? "on" : "off");
			_refreshToggle(sfxToggle, isSfxOn());
		});
		_refreshToggle(sfxToggle, isSfxOn());
	}

	// 只清除，然后重新走LoadScene初始化；不在旧界面补值或刷新。
	Boo::Node2D* clearBtnNode = dynamic_cast<Boo::Node2D*>(_m_ndRowClear->getChildByName("BtnClear"));
	Boo::UIButton* clearBtn = dynamic_cast<Boo::UIButton*>(clearBtnNode ? clearBtnNode->getComponent("UIButton") : nullptr);
	if (clearBtn) {
		clearBtn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
            if (_m_clearingCache) return;
            _m_clearingCache = true;
            Boo::audioManager->playSound("audios/button.mp3");
			GlobalData::resetLocalCache();
            if (auto* app=TowersRising::getInstance()) app->openLoadScene();
		});
	}

}

// 创建设置行：行底图 + 左侧标签文字 + 右侧开关按钮
// (开关按钮默认样式，RowClear中再改造为清理按钮)
void PopupSetting::_createRow(Boo::Node2D* parent, const std::string& name, float y,
                              const std::string& label)
{
	if (!parent) return;
	_m_ndContent->addChild(parent);
	parent->setPosition(10.0f, y, 0.0f);
	parent->setSize(473.0f, 95.0f);
	parent->setAnchor(0.5f, 0.5f);

	// 行底图(设置行底图，尺寸=图片像素)
	Boo::UISprite* rowSprite = dynamic_cast<Boo::UISprite*>(parent->addComponent("UISprite"));
	if (rowSprite) {
		// rowSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(rowSprite, "images/home/home-atlas.atlas#popup-row.png", true);
	}

	// 标签(黑色，左侧)
	Boo::Node2D* labelNode = new Boo::Node2D("Label");
	parent->addChild(labelNode);
	labelNode->setPosition(-93.5f, -1.5f, 0.0f);
	labelNode->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* labelText = dynamic_cast<Boo::UIBMFontText*>(labelNode->addComponent("UIBMFontText"));
	if (labelText) {
		// labelText->setMaterial("shader/ui.mtl");
		labelText->setBMFont("fonts/ink.fnt");
		labelText->setSize(50);
		labelText->setLineHeight(50);
		labelText->setColor(TextColors::Normal);
		labelText->setText(label);
	}

	// 开关按钮(开关拨杆图，右侧，纹理与文字在_refreshToggle中刷新)
	Boo::Node2D* toggleNode = new Boo::Node2D("BtnToggle");
	parent->addChild(toggleNode);
	toggleNode->setPosition(130.0f, -9.0f, 0.0f);
	toggleNode->setSize(93.0f, 49.0f);
	toggleNode->setAnchor(0.5f, 0.5f);
	Boo::UISprite* toggleSprite = dynamic_cast<Boo::UISprite*>(toggleNode->addComponent("UISprite"));
	if (toggleSprite) {
		// toggleSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(toggleSprite, "images/home/home-atlas.atlas#popup-toggle.png", true);
	}
	toggleNode->addComponent("UIButton");
	if (auto* uiButton = dynamic_cast<Boo::UIButton*>(toggleNode->getComponent("UIButton")))
		uiButton->setType(Boo::EUIButtonType::Scale);

	// 开关按钮文字(白色"开"/"关"，位于开关右上方)
	Boo::Node2D* toggleTextNode = new Boo::Node2D("Text");
	toggleNode->addChild(toggleTextNode);
	toggleTextNode->setPosition(25.0f, 17.5f, 0.0f);
	toggleTextNode->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* toggleText = dynamic_cast<Boo::UIBMFontText*>(toggleTextNode->addComponent("UIBMFontText"));
	if (toggleText) {
		// toggleText->setMaterial("shader/ui.mtl");
		toggleText->setBMFont("fonts/ink.fnt");
		toggleText->setSize(43);
		toggleText->setLineHeight(43);
		toggleText->setColor(TextColors::White);
	}
}

// 刷新开关按钮：开=开关拨杆(开态)+"开"，关=开关拨杆(关态)+"关"
void PopupSetting::_refreshToggle(Boo::Node2D* toggleNode, bool on)
{
	if (!toggleNode) return;

	Boo::UISprite* sprite = dynamic_cast<Boo::UISprite*>(toggleNode->getComponent("UISprite"));
	if (sprite) {
		SpriteResource::apply(sprite, on ? "images/home/home-atlas.atlas#popup-toggle.png" : "images/home/home-atlas.atlas#popup-toggle-off.png", true);
	}

	Boo::Node2D* textNode = dynamic_cast<Boo::Node2D*>(toggleNode->getChildByName("Text"));
	Boo::UIBMFontText* text = dynamic_cast<Boo::UIBMFontText*>(textNode ? textNode->getComponent("UIBMFontText") : nullptr);
	if (text) {
		text->setColor(TextColors::White);
		text->setText(on ? "开" : "关");
	}
}

// =========================================================================
// panel动画：show 当前->1.0，hide 当前->0.5(结束后隐藏节点)
// =========================================================================

void PopupSetting::_updatePanelAnim(float deltaTime)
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
