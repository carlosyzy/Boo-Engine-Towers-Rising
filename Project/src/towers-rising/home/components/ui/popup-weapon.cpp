#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "popup-weapon.h"
#include "popup-weapon-item.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/font/bmfont-manager.h"
#include "core/asset/bmfont-asset.h"
#include <algorithm>
#include <cmath>
#include "core/util/fmt-util.h"
#include "core/components/ui/ui-button.h"
#include "core/components/ui/ui-input-event-intercept.h"
#include "core/components/ui/ui-list-view/ui-list-view.h"
#include "core/components/ui/ui-list-view/ui-list-view-item.h"
#include "../../../global/global-config.h"
#include "../../../global/global-data.h"

// panel尺寸与角色弹窗完全一致
static const float kPanelWidth = 664.0f;
static const float kPanelHeight = 824.0f;

// 列表：唯一item内三列排布元素(152x195,同签到普通格宽度,武器item稍高)，
// 列间距175(列x=-175/0/175)，行间距18.5
static const int kRowColumns = 3;
static const float kElementWidth = 152.0f;
static const float kElementHeight = 195.0f;
static const float kElementColSpacing = 175.0f;
static const float kElementRowSpacing = 18.5f;

// 左半区中心x(panel宽664,左半区-332..0,中心-166)
static const float kPreviewCenterX = -166.0f;
static constexpr float kAttributeTagHeight = 79.0f;
static constexpr float kAttributeTagScale = 1.5f;

// 加成信息栏(右半区,整体左对齐x=4)：列x=4/150,行y=190/150/110(名称行y=235下方)
static const float kInfoLeftX = 4.0f;
// Panel texture has 60px of transparent padding; keep another 20px inside the visible edge.
static const float kInfoRightX = kPanelWidth * 0.5f - 60.0f - 20.0f;
static const float kBonusColSpacing = 146.0f;
static const float kBonusRowTop = 190.0f;
static const float kBonusRowSpacing = 24.0f + 10.0f; // 字高24，行间留白10
static const float kUnlockTop = kBonusRowTop - 2 * kBonusRowSpacing - 12.0f - 20.0f - 18.0f;
static const int kBonusMaxCount = 6; // 最多6项加成(两列三行)

// 加成项定义(标签与WeaponConfig字段,显示顺序固定,仅显示非零项)
struct BonusDef {
    const char* label;
    double WeaponConfig::*field;
};
static const BonusDef kBonusDefs[kBonusMaxCount] = {
    {"战力加成", &WeaponConfig::attackAdd},
    {"血量加成", &WeaponConfig::hpAdd},
    {"闪避率加成", &WeaponConfig::dodgeAdd},
    {"暴击率加成", &WeaponConfig::critAdd},
    {"移速加成", &WeaponConfig::moveSpeedAdd},
    {"攻速加成", &WeaponConfig::attackSpeedAdd},
};

// BMFont文本以节点位置为中心渲染(锚点无效)：
// 左对齐：文本节点中心 = 左边界 + 文本实测半宽
static void layoutTextLeft(Boo::Node2D* textNode, Boo::UIBMFontText* text, float leftX)
{
    if (!textNode || !text || !text->getBMFont()) return;
    float w = 0.0f, h = 0.0f;
    Boo::BMFontManager::getInstance()->getTextSize(
        text->getText(), text->getSize(), text->getLineHeight(), text->getBMFont(), w, h);
    if (w <= 0.0f) return;
    textNode->setPosition(leftX + w * 0.5f, textNode->getPosition().getY(), 0.0f);
}

// Actual glyph edges, using the same yoffset/scale calculation as BMFont rendering.
static bool glyphVerticalBounds(Boo::UIBMFontText* text, float& bottom, float& top)
{
    if (!text || !text->getBMFont()) return false;
    bool found=false;
    const float scale=float(text->getSize())/text->getBMFont()->getFontSize();
    for (auto ch:text->getText()) {
        const auto glyph=text->getBMFont()->getGlyphData(ch);
        if (!glyph.id || !glyph.height) continue;
        const float t=text->getLineHeight()*0.5f-glyph.yoffset*scale;
        const float b=t-glyph.height*scale;
        if (!found) {bottom=b;top=t;found=true;}
        else {bottom=std::min(bottom,b);top=std::max(top,t);}
    }
    return found;
}

// 数值紧挨标签右侧：标签按节点中心渲染，右缘=标签中心+标签实测半宽
static void layoutValueAfterLabel(Boo::Node2D* labelNode, Boo::Node2D* valueNode)
{
    auto* labelText = dynamic_cast<Boo::UIBMFontText*>(labelNode ? labelNode->getComponent("UIBMFontText") : nullptr);
    auto* valueText = dynamic_cast<Boo::UIBMFontText*>(valueNode ? valueNode->getComponent("UIBMFontText") : nullptr);
    if (!labelNode || !valueNode || !labelText || !labelText->getBMFont()) return;
    float lw = 0.0f, lh = 0.0f;
    Boo::BMFontManager::getInstance()->getTextSize(
        labelText->getText(), labelText->getSize(), labelText->getLineHeight(), labelText->getBMFont(), lw, lh);
    if (lw <= 0.0f) return;
    // 数值节点中心 = 标签右缘 + 间隙 + 数值实测半宽
    float vw = 0.0f, vh = 0.0f;
    if (valueText && valueText->getBMFont()) {
        Boo::BMFontManager::getInstance()->getTextSize(
            valueText->getText(), valueText->getSize(), valueText->getLineHeight(), valueText->getBMFont(), vw, vh);
    }
    valueNode->setPosition(labelNode->getPosition().getX() + lw * 0.5f + 4.0f + vw * 0.5f,
                           valueNode->getPosition().getY(), 0.0f);
}

PopupWeapon::PopupWeapon(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_ndMask(nullptr)
	, _m_ndPanel(nullptr)
	, _m_ndBg(nullptr)
	, _m_ndContent(nullptr)
	, _m_ndTitleBar(nullptr)
	, _m_ndTitle(nullptr)
	, _m_ndClose(nullptr)
	, _m_ndPreviewWeapon(nullptr)
	, _m_ndPreviewArrow(nullptr)
	, _m_ndLockTag(nullptr)
	, _m_ndWeaponName(nullptr)
	, _m_ndBtnUse(nullptr)
	, _m_ndListView(nullptr)
	, _m_ndItemRow(nullptr)
	, _m_listView(nullptr)
	, _m_previewWeaponId(-1)
	, _m_onWeaponUsed(nullptr)
	, _m_isAnimating(false)
	, _m_isHiding(false)
	, _m_animTime(0.0f)
	, _m_animDuration(0.15f)
	, _m_animFromScale(0.5f)
	, _m_animToScale(1.0f)
{
}

PopupWeapon::~PopupWeapon() {}

void PopupWeapon::OnAwake()
{
	_createMask();
	_createPanel();
	// 不播动画，首次show时弹出
}

void PopupWeapon::OnEnable() {}

void PopupWeapon::Update(float deltaTime)
{
	_updatePanelAnim(deltaTime);
    if (_m_stampAnimating && _m_ndUsedStamp) {
        // Wait until the atlas is ready so the full 10 -> 1 impact is visible.
        if (SpriteResource::ready("images/home/home-atlas.atlas#weapon-used-stamp-round.png")) {
            _m_stampTime += deltaTime;
            constexpr float targetY=128.0f;
            constexpr float windup=0.08f, strike=0.24f, settle=0.30f;
            if (_m_stampTime < windup) {
                // A brief hold makes the subsequent accelerating strike readable.
                _m_ndUsedStamp->setPosition(300.0f,400.0f,0.0f);
                _m_ndUsedStamp->setScale(10.0f,10.0f,1.0f);
            } else if (_m_stampTime < windup+strike) {
                const float t=(_m_stampTime-windup)/strike;
                const float fall=t*t*t*t; // ease-in quartic: fastest just before impact
                const float scale=10.0f-9.0f*fall;
                _m_ndUsedStamp->setPosition(300.0f*(1.0f-fall),400.0f+(targetY-400.0f)*fall,0.0f);
                _m_ndUsedStamp->setScale(scale,scale,1.0f);
            } else {
                const float t=std::min(1.0f,(_m_stampTime-windup-strike)/settle);
                // Hard contact with a uniform rebound, preserving the circular stamp.
                const float envelope=(1.0f-t)*(1.0f-t)*(1.0f-t);
                const float bounce=std::cos(t*15.707963f)*envelope;
                _m_ndUsedStamp->setPosition(0.0f,targetY,0.0f);
                const float scale=1.0f-0.08f*bounce;
                _m_ndUsedStamp->setScale(scale,scale,1.0f);
                if (_m_ndPanel) {
                    _m_ndPanel->setPosition(4.0f*envelope*std::sin(t*47.12389f),
                        -2.0f-9.0f*envelope*std::cos(t*37.69911f),0.0f);
                }
                if(t>=1.0f) {
                    _m_stampAnimating=false;
                    _m_ndUsedStamp->setScale(1.0f,1.0f,1.0f);
                    if(_m_ndPanel) _m_ndPanel->setPosition(0.0f,-2.0f,0.0f);
                }
            }
        }
    }
}

void PopupWeapon::LateUpdate(float deltaTime) {}

void PopupWeapon::OnDisable() {}

void PopupWeapon::OnDestroy()
{
}

void PopupWeapon::show()
{
	// 预览重置为当前装备的武器
	_m_previewWeaponId = GlobalData::playerWeaponId;

	// 刷新预览
	_refreshPreview();

	// 激活节点(已激活无操作)，mask直接显示
	if (_node) {
		_node->setActive(true);
	}

	// 重建列表(唯一item,内含全部元素,宽高按数量重置)并刷新元素数据
	if (_m_listView) {
		_m_listView->initListView(1, 0);
	}
	_rebuildElements();
	_refreshItems();

	// panel弹出动画：当前scale -> 1.0
	_m_isHiding = false;
	_m_isAnimating = true;
	_m_animTime = 0.0f;
	if (_m_ndPanel) {
		_m_animFromScale = _m_ndPanel->getScale().getX();
	}
	_m_animToScale = 1.0f;
}

void PopupWeapon::hide()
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
// 遮罩创建(统一结构：720x1600默认图+黑色半透明+点击关闭+拦截)
// =========================================================================

void PopupWeapon::_createMask()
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
// 面板创建(含bg/标题栏/关闭按钮/武器预览/武器名/列表视口)
// =========================================================================

void PopupWeapon::_createPanel()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// panel是面板本体：尺寸=底板尺寸(缩放动画以面板中心对称)
	_m_ndPanel = new Boo::Node2D("panel");
	node->addChild(_m_ndPanel);
	_m_ndPanel->setPosition(0.0f, -2.0f, 0.0f);
	_m_ndPanel->setSize(kPanelWidth, kPanelHeight);
	_m_ndPanel->setAnchor(0.5f, 0.5f);
	_m_ndPanel->setScale(0.5f, 0.5f, 0.5f); // 初始0.5，show时弹出

	// 点击面板区域不触发后面的事件
	_m_ndPanel->addComponent("UIInputEventIntercept");

	// bg：panel第一个子节点，底板(统一弹窗底板图，尺寸=panel)
	_m_ndBg = new Boo::Node2D("bg");
	_m_ndPanel->addChild(_m_ndBg);
	_m_ndBg->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndBg->setSize(kPanelWidth, kPanelHeight);
	_m_ndBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite* bgSprite = dynamic_cast<Boo::UISprite*>(_m_ndBg->addComponent("UISprite"));
	if (bgSprite) {
		// bgSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(bgSprite, "images/home/popup-panel-0.png", true);
	}

	// TitleBar：panel第二个子节点，标题栏容器(@(0,0)，子节点直接用panel局部坐标)
	_m_ndTitleBar = new Boo::Node2D("TitleBar");
	_m_ndPanel->addChild(_m_ndTitleBar);
	_m_ndTitleBar->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndTitleBar->setSize(kPanelWidth, kPanelHeight);
	_m_ndTitleBar->setAnchor(0.5f, 0.5f);

	// TitleBar内bg：统一标题细线
	Boo::Node2D* titleBarBg = new Boo::Node2D("bg");
	_m_ndTitleBar->addChild(titleBarBg);
	titleBarBg->setPosition(0.0f, 281.0f, 0.0f);
	titleBarBg->setSize(556.0f, 2.0f);
	titleBarBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite* titleBarSprite = dynamic_cast<Boo::UISprite*>(titleBarBg->addComponent("UISprite"));
	if (titleBarSprite) {
		// titleBarSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(titleBarSprite, "images/home/popup-title-line-0.png", true);
	}

	// Title：标题文字"武器"(fs75,纯黑)
	_m_ndTitle = new Boo::Node2D("Title");
	_m_ndTitleBar->addChild(_m_ndTitle);
	_m_ndTitle->setPosition(0.0f, 313.0f, 0.0f);
	_m_ndTitle->setSize(240.0f, 100.0f);
	_m_ndTitle->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* titleText = dynamic_cast<Boo::UIBMFontText*>(_m_ndTitle->addComponent("UIBMFontText"));
	if (titleText) {
		// titleText->setMaterial("shader/ui.mtl");
		titleText->setBMFont("fonts/ink.fnt");
		titleText->setSize(60);
		titleText->setLineHeight(60);
		titleText->setColor(TextColors::Normal);
		titleText->setText("武器");
	}

	// Content：panel第三个子节点，内容区容器(@(0,0)与panel同尺寸，子节点直接用panel局部坐标)
	_m_ndContent = new Boo::Node2D("Content");
	_m_ndPanel->addChild(_m_ndContent);
	_m_ndContent->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndContent->setSize(kPanelWidth, kPanelHeight);
	_m_ndContent->setAnchor(0.5f, 0.5f);

    // 与建筑信息界面相同的细棕色分隔线，分开左侧武器和右侧详情。
    auto* divider = new Boo::Node2D("OverviewDivider");
    _m_ndContent->addChild(divider);
    divider->setAnchor(0.5f,0.5f);
    divider->setPosition(-26.0f,140.0f,0.0f);
    divider->setSize(1.0f,182.0f);
    auto* dividerSprite=dynamic_cast<Boo::UISprite*>(divider->addComponent("UISprite"));
    if(dividerSprite) {
        SpriteResource::apply(dividerSprite,Boo::AssetBuiltinTexture::Default);
        dividerSprite->setColor(0.46f,0.36f,0.24f,0.22f);
    }

	// BtnClose：关闭按钮(圆底红X图，中心点位于弹窗panel右上角)
	_m_ndClose = new Boo::Node2D("BtnClose");
	_m_ndPanel->addChild(_m_ndClose);
	_m_ndClose->setPosition(kPanelWidth / 2.0f - 50.0f, kPanelHeight / 2.0f - 50.0f, 0.0f);
	_m_ndClose->setSize(54.0f, 54.0f);
	_m_ndClose->setAnchor(0.5f, 0.5f);
	Boo::UISprite* closeSprite = dynamic_cast<Boo::UISprite*>(_m_ndClose->addComponent("UISprite"));
	if (closeSprite) {
		// closeSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(closeSprite, "images/home/home-atlas.atlas#BtnClose.png", true);
	}
	_m_ndClose->addComponent("UIButton");
	Boo::UIButton* closeBtn = dynamic_cast<Boo::UIButton*>(_m_ndClose->getComponent("UIButton"));
	closeBtn->setType(Boo::EUIButtonType::Scale);
	if (closeBtn) {
		closeBtn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			Boo::audioManager->playSound("audios/button.mp3");
			hide();
		});
	}

	// =========================================================================
	// WeaponPreview：武器预览(弓+配套技能箭,左半区中心(x=-166),弓朝右上角旋转+50°)
	// 弓高170按配表宽高比例定宽(避免拉伸)；
	// 箭170x28置于弓前方(当前仍为+50°方向,待后续与弓对齐)。
	// =========================================================================
	_m_ndPreviewWeapon = new Boo::Node2D("Weapon");
	_m_ndContent->addChild(_m_ndPreviewWeapon);
	_m_ndPreviewWeapon->setPosition(kPreviewCenterX, 172.0f, 0.0f);
	_m_ndPreviewWeapon->setSize(52.0f, 170.0f); // show中按武器配表比例刷新
	_m_ndPreviewWeapon->setAnchor(0.5f, 0.5f);
	_m_ndPreviewWeapon->setEulerAngles(0.0f, 0.0f, 50.0f); // 朝右上角50°
	Boo::UISprite* weaponSprite = dynamic_cast<Boo::UISprite*>(_m_ndPreviewWeapon->addComponent("UISprite"));
	if (weaponSprite) {
		// weaponSprite->setMaterial("shader/ui.mtl");
		weaponSprite->setSizeMode(Boo::ESizeMode::Custom);
	}

	// Arrow：配套技能箭(与弓同位置同角度(-166,172)/+50°,中心重叠)
	_m_ndPreviewArrow = new Boo::Node2D("Arrow");
	_m_ndContent->addChild(_m_ndPreviewArrow);
	_m_ndPreviewArrow->setPosition(kPreviewCenterX, 172.0f, 0.0f); // 与弓同位置
	_m_ndPreviewArrow->setSize(170.0f, 28.0f);
	_m_ndPreviewArrow->setAnchor(0.5f, 0.5f);
	_m_ndPreviewArrow->setEulerAngles(0.0f, 0.0f, 50.0f); // 与弓同角度(朝右上角50°)
	Boo::UISprite* arrowSprite = dynamic_cast<Boo::UISprite*>(_m_ndPreviewArrow->addComponent("UISprite"));
	if (arrowSprite) {
		// arrowSprite->setMaterial("shader/ui.mtl");
		arrowSprite->setSizeMode(Boo::ESizeMode::Custom);
	}

	_createAttributeTag();

	// =========================================================================
	// LockTag：未解锁标记(锁图标+未解锁文本,弓箭右侧/右半信息栏左侧之间,
	// 同称号弹窗样式,预览武器未解锁时显示)
	// =========================================================================
	_m_ndLockTag = new Boo::Node2D("LockTag");
	_m_ndContent->addChild(_m_ndLockTag);
	_m_ndLockTag->setPosition(kPreviewCenterX + 92.0f, 220.0f, 0.0f); // 武器图标右上角
	_m_ndLockTag->setScale(0.65f, 0.65f, 0.65f);
	_m_ndLockTag->setSize(120.0f, 130.0f);
	_m_ndLockTag->setAnchor(0.5f, 0.5f);

	// Lock：锁图标(52x52,同称号弹窗lock-closed)
	Boo::Node2D* lockIconNode = new Boo::Node2D("Lock");
	_m_ndLockTag->addChild(lockIconNode);
	lockIconNode->setPosition(0.0f, 32.0f, 0.0f);
	lockIconNode->setSize(52.0f, 52.0f);
	lockIconNode->setAnchor(0.5f, 0.5f);
	Boo::UISprite* lockIconSprite = dynamic_cast<Boo::UISprite*>(lockIconNode->addComponent("UISprite"));
	if (lockIconSprite) {
		// lockIconSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(lockIconSprite, "images/home/home-atlas.atlas#lock-closed.png", true);
	}

	// Text：未解锁文本(fs30纯黑,锁图标下方)
	Boo::Node2D* lockTextNode = new Boo::Node2D("Text");
	_m_ndLockTag->addChild(lockTextNode);
	lockTextNode->setPosition(0.0f, -20.0f, 0.0f);
	lockTextNode->setSize(120.0f, 38.0f);
	lockTextNode->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* lockText = dynamic_cast<Boo::UIBMFontText*>(lockTextNode->addComponent("UIBMFontText"));
	if (lockText) {
		// lockText->setMaterial("shader/ui.mtl");
		lockText->setBMFont("fonts/ink.fnt");
		lockText->setSize(30);
		lockText->setLineHeight(30);
		lockText->setColor(TextColors::Normal);
		lockText->setText("未解锁");
	}
	_m_ndLockTag->setActive(false);

	// WeaponName：预览武器名(右半信息栏顶部,左对齐x=4,fs42纯黑)
	_m_ndWeaponName = new Boo::Node2D("WeaponName");
	_m_ndContent->addChild(_m_ndWeaponName);
	_m_ndWeaponName->setPosition(0.0f, 225.0f, 0.0f);
	_m_ndWeaponName->setSize(400.0f, 60.0f);
	_m_ndWeaponName->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* nameText = dynamic_cast<Boo::UIBMFontText*>(_m_ndWeaponName->addComponent("UIBMFontText"));
	if (nameText) {
		// nameText->setMaterial("shader/ui.mtl");
		nameText->setBMFont("fonts/ink.fnt");
		nameText->setSize(42);
		nameText->setLineHeight(42);
		nameText->setColor(TextColors::Normal);
		nameText->setText("");
	}

	// =========================================================================
	// BtnUse：使用按钮(98.4x52.5,底图同称号/角色弹窗使用按钮,右半信息栏名称行右侧，
	// 预览武器已解锁且非装备中时显示,点击装备预览武器)
	// =========================================================================
	_m_ndBtnUse = new Boo::Node2D("BtnUse");
	_m_ndContent->addChild(_m_ndBtnUse);
	_m_ndBtnUse->setPosition(kPreviewCenterX, 24.0f, 0.0f); // 名称行右侧(右半信息栏)
	_m_ndBtnUse->setSize(196.8f, 67.33125f);
    _m_ndBtnUse->setScale(0.8f, 0.8f, 1.0f);
	_m_ndBtnUse->setAnchor(0.5f, 0.5f);
	Boo::UISprite* useSprite = dynamic_cast<Boo::UISprite*>(_m_ndBtnUse->addComponent("UISprite"));
	if (useSprite) {
		// useSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(useSprite, "images/home/home-atlas.atlas#popup-btn-claim.png", true);
	}

	// 按钮文字(同称号弹窗使用按钮样式：fs38,#fff8eaff)
	Boo::Node2D* useTextNode = new Boo::Node2D("Text");
    _m_ndBtnUseText=useTextNode;
	_m_ndBtnUse->addChild(useTextNode);
	useTextNode->setPosition(0.0f, 1.0f, 0.0f);
	useTextNode->setSize(135.0f, 60.0f);
	useTextNode->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* useText = dynamic_cast<Boo::UIBMFontText*>(useTextNode->addComponent("UIBMFontText"));
	if (useText) {
		// useText->setMaterial("shader/ui.mtl");
		useText->setBMFont("fonts/ink.fnt");
		useText->setSize(49);
		useText->setLineHeight(49);
		useText->setColor(TextColors::White);
		useText->setText("使用");
	}
	_m_ndBtnUse->addComponent("UIButton");
	Boo::UIButton* useBtn = dynamic_cast<Boo::UIButton*>(_m_ndBtnUse->getComponent("UIButton"));
	useBtn->setType(Boo::EUIButtonType::Scale);
	if (useBtn) {
		useBtn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			_useWeapon(_m_previewWeaponId);
		});
	}
	_m_ndBtnUse->setActive(false);
    // Non-interactive locked placeholder, matching the action button's text layout.
    auto* lockedLabel = new Boo::Node2D("LockedActionLabel");
    _m_ndContent->addChild(lockedLabel);
    lockedLabel->setPosition(kPreviewCenterX,24.8f,0);
    lockedLabel->setSize(135.0f,60.0f);
    lockedLabel->setAnchor(0.5f,0.5f);
    lockedLabel->setScale(0.8f,0.8f,1.0f);
    auto* lockedText=dynamic_cast<Boo::UIBMFontText*>(lockedLabel->addComponent("UIBMFontText"));
    lockedText->setBMFont("fonts/ink.fnt");
    lockedText->setSize(49); lockedText->setLineHeight(49);
    lockedText->setText("未解锁"); lockedText->setColor(TextColors::Negative);
    lockedLabel->setActive(false);


    // 未解锁条件放在右侧信息下方，碎片、金币上下两行。
    _m_ndUnlockInfo=new Boo::Node2D("UnlockInfo");
    _m_ndContent->addChild(_m_ndUnlockInfo);
    _m_ndUnlockInfo->setPosition(0,kUnlockTop,0);
    _m_ndUnlockInfo->setSize(304,80);
    _m_ndUnlockInfo->setAnchor(0.5f,0.5f);
    for(int i=0;i<2;++i) {
        auto* icon=new Boo::Node2D(i==0?"FragmentIcon":"GoldIcon");
        _m_ndUnlockInfo->addChild(icon);
        icon->setPosition(kInfoLeftX + 16.0f,-i*44.0f,0);icon->setSize(32,32);icon->setAnchor(0.5f,0.5f);
        auto* s=dynamic_cast<Boo::UISprite*>(icon->addComponent("UISprite"));
        if(s) {s->setSizeMode(Boo::ESizeMode::Custom);SpriteResource::apply(s,i==0?"images/icons/icons-atlas.atlas#frag-weapon.png":"images/icons/icons-atlas.atlas#icon-gold.png");}
        auto* caption=new Boo::Node2D(i==0?"FragmentLabel":"GoldLabel");
        _m_ndUnlockInfo->addChild(caption);
        caption->setPosition(kInfoLeftX + 44.0f,-i*44.0f,0);caption->setSize(80,36);caption->setAnchor(0.5f,0.5f);
        auto* captionText=dynamic_cast<Boo::UIBMFontText*>(caption->addComponent("UIBMFontText"));
        if(captionText){captionText->setBMFont("fonts/ink.fnt");captionText->setSize(28);captionText->setLineHeight(32);captionText->setColor(TextColors::Normal);captionText->setText(i==0?"碎片：":"金币：");}
        auto* label=new Boo::Node2D(i==0?"FragmentCount":"GoldCount");
        _m_ndUnlockInfo->addChild(label);label->setPosition(48,-i*44.0f,0);label->setSize(244,36);label->setAnchor(0.5f,0.5f);
        auto* text=dynamic_cast<Boo::UIBMFontText*>(label->addComponent("UIBMFontText"));
        if(text){text->setBMFont("fonts/ink.fnt");text->setSize(28);text->setLineHeight(32);text->setText("");}
        // Thin rule and right-aligned requirement state, inset 20 from the detail edge.
        auto* rule = new Boo::Node2D("RequirementRule" + std::to_string(i));
        _m_ndUnlockInfo->addChild(rule);
        rule->setAnchor(0.5f,0.5f); rule->setPosition((kInfoLeftX+kInfoRightX)*0.5f,-i*44.0f-21,0); rule->setSize(kInfoRightX-kInfoLeftX,1);
        auto* ruleSprite=dynamic_cast<Boo::UISprite*>(rule->addComponent("UISprite"));
        SpriteResource::apply(ruleSprite,"images/home/popup-title-line-0.png",true);
        auto* state = new Boo::Node2D(i==0?"FragmentState":"GoldState");
        _m_ndUnlockInfo->addChild(state);
        state->setAnchor(0.5f,0.5f); state->setPosition(256,-i*44.0f,0); state->setSize(90,36);
        auto* status=dynamic_cast<Boo::UIBMFontText*>(state->addComponent("UIBMFontText"));
        status->setBMFont("fonts/ink.fnt"); status->setSize(28); status->setLineHeight(32);
    }
	// 加成信息节点(右半信息栏,两列)
	_createBonusEntries();

	// 列表视口
	_createListView();
    _m_ndUsedStamp = new Boo::Node2D("UsedStamp");
    _m_ndContent->addChild(_m_ndUsedStamp);
    _m_ndUsedStamp->setAnchor(0.5f,0.5f);
    _m_ndUsedStamp->setSize(160.0f,160.0f);
    _m_ndUsedStamp->setEulerAngles(0.0f,0.0f,-25.0f);
    // Information area extends from the title rule (281) to the list top (-25).
    _m_ndUsedStamp->setPosition(0.0f,(281.0f-25.0f)*0.5f,0.0f);
    auto* stampSprite=dynamic_cast<Boo::UISprite*>(_m_ndUsedStamp->addComponent("UISprite"));
    stampSprite->setSizeMode(Boo::ESizeMode::Custom);
    SpriteResource::apply(stampSprite,"images/home/home-atlas.atlas#weapon-used-stamp-round.png",true);
    _m_ndUsedStamp->setActive(false);

}

// 创建加成信息节点(右半信息栏,两列三行:标签fs24纯黑+数值fs24深红,
// 标签左对齐列首(x=4/150),数值紧挨标签右侧,刷新时按非零项填充显示)
void PopupWeapon::_createBonusEntries()
{
	if (!_m_ndContent) return;

	for (int i = 0; i < kBonusMaxCount; i++) {
		const int col = i % 2;
		const int row = i / 2;
		const float x = col * kBonusColSpacing;
		const float y = kBonusRowTop - row * kBonusRowSpacing;

		// 标签(左对齐列首,实际位置在刷新时按实测宽度重排)
		Boo::Node2D* labelNode = new Boo::Node2D("BonusLabel" + std::to_string(i));
		_m_ndContent->addChild(labelNode);
		labelNode->setPosition(x, y, 0.0f);
		labelNode->setSize(130.0f, 45.0f);
		labelNode->setAnchor(0.5f, 0.5f);
		Boo::UIBMFontText* labelText = dynamic_cast<Boo::UIBMFontText*>(labelNode->addComponent("UIBMFontText"));
		if (labelText) {
			// labelText->setMaterial("shader/ui.mtl");
			labelText->setBMFont("fonts/ink.fnt");
			labelText->setSize(30);
			labelText->setLineHeight(30);
			labelText->setColor(TextColors::Normal);
			labelText->setText("");
		}

		// 数值(紧挨标签右侧,实际位置在刷新时重排)
		Boo::Node2D* valueNode = new Boo::Node2D("BonusValue" + std::to_string(i));
		_m_ndContent->addChild(valueNode);
		valueNode->setPosition(x, y, 0.0f);
		valueNode->setSize(110.0f, 45.0f);
		valueNode->setAnchor(0.5f, 0.5f);
		Boo::UIBMFontText* valueText = dynamic_cast<Boo::UIBMFontText*>(valueNode->addComponent("UIBMFontText"));
		if (valueText) {
			// valueText->setMaterial("shader/ui.mtl");
			valueText->setBMFont("fonts/ink.fnt");
			valueText->setSize(30);
			valueText->setLineHeight(30);
			valueText->setColor(TextColors::Positive); // 深红,同角色弹窗加成数值
			valueText->setText("");
		}

		labelNode->setActive(false);
		valueNode->setActive(false);
		_m_ndBonusLabels.push_back(labelNode);
		_m_ndBonusValues.push_back(valueNode);
	}
}

// 创建列表视口：节点+UIListView(垂直滚动,唯一item内三列排布元素)
void PopupWeapon::_createListView()
{
	if (!_m_ndContent) return;

	// ListBg：列表背景(listview节点下层，先于ListView创建保证渲染在其下)，
	// 使用item同款底图，染淡沙色与item的淡米色区分但不突兀(尺寸同称号弹窗)
	Boo::Node2D* listBg = new Boo::Node2D("ListBg");
	_m_ndContent->addChild(listBg);
	listBg->setPosition(0.0f, -170.0f, 0.0f);
	listBg->setSize(550.0f, 310.0f);
	listBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite* bgSprite = dynamic_cast<Boo::UISprite*>(listBg->addComponent("UISprite"));
	if (bgSprite) {
		// bgSprite->setMaterial("shader/ui.mtl");
		bgSprite->setSizeMode(Boo::ESizeMode::Custom);
		SpriteResource::apply(bgSprite, "images/home/weapon-list-bg.png", true);
		bgSprite->setColor(1.0f, 1.0f, 1.0f, 1.0f);
	}

	// ListView：列表视口(560x290,位于武器名下方,同称号弹窗)
	_m_ndListView = new Boo::Node2D("ListView");
	_m_ndContent->addChild(_m_ndListView);
	_m_ndListView->setPosition(0.0f, -170.0f, 0.0f);
	_m_ndListView->setSize(560.0f, 290.0f);
	_m_ndListView->setAnchor(0.5f, 0.5f);

	_m_listView = dynamic_cast<Boo::UIListView*>(_m_ndListView->addComponent("UIListView"));
	if (_m_listView) {
		// item创建工厂：唯一item节点(元素容器,元素在_rebuildElements中添加)
		_m_listView->onCreateItemCallback([this]() { return _createItemNode(); });
		// 展示列表在show时重建，这里先按0初始化
		_m_listView->initListView(0, 0);
	}
}

// 列表item工厂：创建唯一item节点(元素容器)，创建后立即填充全部元素
Boo::Node2D* PopupWeapon::_createItemNode()
{
	// 唯一item节点(宽高在_rebuildElements中按实际数量重置)
	_m_ndItemRow = new Boo::Node2D("ItemRow");
	_m_ndItemRow->setSize(502.0f, kElementHeight);
	_m_ndItemRow->setAnchor(0.5f, 0.5f);

	// 按实际数量创建全部元素(三列排布)并重置item宽高
	_rebuildElements();

	return _m_ndItemRow;
}

// 在唯一item内按实际数量创建元素节点(一个节点+PopupWeaponItem组件，
// 三列排布，x=-175/0/175，y自item顶部往下)，并重置item宽高(宽502,高=行数*元素高+行间距)
void PopupWeapon::_rebuildElements()
{
	if (!_m_ndItemRow) return;

	const std::vector<int>& weaponIds = GlobalConfig::getAllWeaponIds();
	const int count = (int)weaponIds.size();

	// 元素节点按需创建(只创建一次，后续复用)
	for (int i = (int)_m_items.size(); i < count; i++) {
		Boo::Node2D* elemNode = new Boo::Node2D("Element" + std::to_string(i));
		_m_ndItemRow->addChild(elemNode);
		elemNode->setSize(kElementWidth, kElementHeight);
		elemNode->setAnchor(0.5f, 0.5f);

		// 绑定自定义元素组件(详细显示与点击监听在PopupWeaponItem内实现)
		PopupWeaponItem* item = dynamic_cast<PopupWeaponItem*>(elemNode->addComponent("PopupWeaponItem"));
		if (item) {
			_m_items.push_back(item);
		}
	}

	// 重置item宽高(宽502=3列对齐宽度,高=行数*元素高+行间距)
	const int rowCount = (count + kRowColumns - 1) / kRowColumns;
	const float itemHeight = rowCount > 0
		? rowCount * kElementHeight + (rowCount - 1) * kElementRowSpacing
		: kElementHeight;
	_m_ndItemRow->setSize(502.0f, itemHeight);

	// 三列排布元素位置(x=-175/0/175,同签到普通格列位,居中；y自item顶部往下)
	for (int i = 0; i < (int)_m_items.size(); i++) {
		Boo::Node2D* elemNode = dynamic_cast<Boo::Node2D*>(_m_items[i]->getNode());
		if (!elemNode) continue;
		const int col = i % kRowColumns;
		const int row = i / kRowColumns;
		elemNode->setPosition((col - (kRowColumns - 1) / 2.0f) * kElementColSpacing,
		                      itemHeight / 2.0f - kElementHeight / 2.0f - row * (kElementHeight + kElementRowSpacing),
		                      0.0f);
	}
}

// 刷新全部元素数据(预览/使用中状态)
void PopupWeapon::_refreshItems()
{
	const std::vector<int>& weaponIds = GlobalConfig::getAllWeaponIds();

	for (size_t i = 0; i < _m_items.size(); i++) {
		if (i < weaponIds.size()) {
			// 每次show/刷新都重新初始化：数据与点击回调
			_m_items[i]->setData(weaponIds[i]);
			_m_items[i]->setClickCallback([this](int weaponId) { _previewWeapon(weaponId); }); // item内部监听点击,回调切换预览
			_m_items[i]->setSelected(weaponIds[i] == _m_previewWeaponId);          // 预览中=选中绿底
			_m_items[i]->setLocked(!GlobalData::isWeaponUnlocked(weaponIds[i]));  // 未解锁=锁图标+暗底
			_m_items[i]->setInUse(weaponIds[i] == GlobalData::playerWeaponId);     // 装备中=使用中文本
		}
	}
}

// 按当前预览武器刷新预览区：弓贴图/尺寸(高度170按配表宽高比例)、配套箭、武器名
void PopupWeapon::_refreshPreview()
{
	const WeaponConfig* config = GlobalConfig::getWeaponConfig(_m_previewWeaponId);

	// 弓：贴图+按配表宽高比例定尺寸(高170,避免拉伸)
	Boo::UISprite* weaponSprite = dynamic_cast<Boo::UISprite*>(_m_ndPreviewWeapon ? _m_ndPreviewWeapon->getComponent("UISprite") : nullptr);
	if (weaponSprite) {
		if (config && !config->frameIdleRes.empty()) {
			if (config->height > 0.0f && config->width > 0.0f) {
				_m_ndPreviewWeapon->setSize(170.0f * config->width / config->height, 170.0f);
			}
			SpriteResource::apply(weaponSprite, config->frameIdleRes, true); // 武器图非预载，异步加载
			_m_ndPreviewWeapon->setActive(true);
		} else {
			_m_ndPreviewWeapon->setActive(false); // 无武器配置时隐藏
		}
	}

	// 箭：配套技能箭(序列帧技能无单图时隐藏)
	Boo::UISprite* arrowSprite = dynamic_cast<Boo::UISprite*>(_m_ndPreviewArrow ? _m_ndPreviewArrow->getComponent("UISprite") : nullptr);
	if (arrowSprite) {
		if (config && config->skill.isFrame == 0 && !config->skill.frameRes.empty()) {
			SpriteResource::apply(arrowSprite, config->skill.frameRes, true); // 技能箭图非预载，异步加载
			_m_ndPreviewArrow->setActive(true);
		} else {
			_m_ndPreviewArrow->setActive(false);
		}
	}

	_refreshAttributeTag(config);

	// 武器名(右半信息栏顶部,左对齐x=4:中心=实测半宽)
	Boo::UIBMFontText* nameText = dynamic_cast<Boo::UIBMFontText*>(_m_ndWeaponName ? _m_ndWeaponName->getComponent("UIBMFontText") : nullptr);
	if (nameText) {
		nameText->setText(config ? config->name : "");
		layoutTextLeft(_m_ndWeaponName, nameText, kInfoLeftX);
	}

	// 加成信息(右半信息栏,仅显示配置非零项,一行两个)
	_refreshBonuses(config);

	// 未解锁标记：预览武器未解锁时显示(弓箭右侧/信息栏左侧)
	const bool unlocked = GlobalData::isWeaponUnlocked(_m_previewWeaponId);
    _m_stampAnimating=false;
    if(_m_ndPanel) _m_ndPanel->setPosition(0.0f,-2.0f,0.0f);
    if(_m_ndUsedStamp) {
        _m_ndUsedStamp->setScale(1.0f,1.0f,1.0f);
        _m_ndUsedStamp->setPosition(0.0f,128.0f,0.0f);
        _m_ndUsedStamp->setActive(unlocked && _m_previewWeaponId==GlobalData::playerWeaponId);
    }

	if (_m_ndLockTag) {
		_m_ndLockTag->setActive(!unlocked);
	}

    const bool requirementsMet=config && GlobalData::getWeaponFragments()>=config->unlockFragment &&
        GlobalData::getPlayerGold()>=config->unlockGold;
    for(auto* child:_m_ndContent->getChildren()) {
        if(child->getName()=="LockedActionLabel") {
            const bool inUse=unlocked && _m_previewWeaponId==GlobalData::playerWeaponId;
            child->setActive(config && (inUse || (!unlocked && !requirementsMet)));
            auto* text=dynamic_cast<Boo::UIBMFontText*>(child->getComponent("UIBMFontText"));
            if(text) {
                text->setText(inUse?"已使用":"未解锁");
                text->setColor(inUse?TextColors::Positive:TextColors::Negative);
            }
        }
    }
	// 使用按钮：预览武器已解锁且非装备中时显示(名称行右侧)
	if (_m_ndBtnUse) {
        const bool canUnlock = config && GlobalData::getWeaponFragments() >= config->unlockFragment &&
            GlobalData::getPlayerGold() >= config->unlockGold;
		_m_ndBtnUse->setActive(config && (unlocked ? _m_previewWeaponId != GlobalData::playerWeaponId : canUnlock));
	}
    if(_m_ndBtnUseText) {
        auto* text=dynamic_cast<Boo::UIBMFontText*>(_m_ndBtnUseText->getComponent("UIBMFontText"));
        if(text) text->setText(unlocked?"使用":"解锁");
    }
    if(_m_ndUnlockInfo) {
        _m_ndUnlockInfo->setActive(config && !unlocked);
        if(config) {
            for(auto* child:_m_ndUnlockInfo->getChildren()) {
                auto* text=dynamic_cast<Boo::UIBMFontText*>(child->getComponent("UIBMFontText"));
                if(!text || (child->getName()!="FragmentCount" && child->getName()!="GoldCount")) continue;
                const bool fragment=child->getName()=="FragmentCount";
                const int have=fragment?GlobalData::getWeaponFragments():GlobalData::getPlayerGold();
                const int need=fragment?config->unlockFragment:config->unlockGold;
                text->setText(std::to_string(have)+"/"+std::to_string(need));
                text->setColor(have>=need?TextColors::Positive:TextColors::Negative);
                for(auto* sibling:_m_ndUnlockInfo->getChildren()) {
                    if(sibling->getName()!=(fragment?"FragmentState":"GoldState")) continue;
                    auto* state=dynamic_cast<Boo::UIBMFontText*>(sibling->getComponent("UIBMFontText"));
                    if(!state) continue;
                    state->setText(have>=need?"已达成":"未达成");
                    state->setColor(have>=need?TextColors::Positive:TextColors::Negative);
                    float w=0,h=0;
                    Boo::BMFontManager::getInstance()->getTextSize(state->getText(),state->getSize(),state->getLineHeight(),state->getBMFont(),w,h);
                    sibling->setPosition(kInfoRightX-w*0.5f,sibling->getPosition().getY(),0);
                }
                for(auto* sibling:_m_ndUnlockInfo->getChildren()) {
                    if(sibling->getName()!=(fragment?"FragmentLabel":"GoldLabel")) continue;
                    auto* caption=dynamic_cast<Boo::Node2D*>(sibling);
                    auto* captionText=dynamic_cast<Boo::UIBMFontText*>(sibling->getComponent("UIBMFontText"));
                    layoutTextLeft(caption,captionText,kInfoLeftX + 44.0f);
                    layoutValueAfterLabel(caption,dynamic_cast<Boo::Node2D*>(child));
                    break;
                }
            }
        }
    }
}

// 刷新加成信息(右半信息栏,两列,仅显示配置非零项,一行两个加成)：
// 标签左对齐列首(x=4/150),数值紧挨标签右侧,加成比例显示为"+整数%"(四舍五入)
void PopupWeapon::_refreshBonuses(const WeaponConfig* config)
{
	// 收集非零加成(顺序固定：战力/血量/闪避率/暴击率/移速/攻速)
	const char* labels[kBonusMaxCount];
	double values[kBonusMaxCount];
	int count = 0;
	if (config) {
		for (int i = 0; i < kBonusMaxCount; i++) {
			const double add = config->*kBonusDefs[i].field;
			if (add != 0.0) {
				labels[count] = kBonusDefs[i].label;
				values[count] = add;
				count++;
			}
		}
	}

	// 填充节点(一行两个)：标签左对齐列首,数值紧挨标签右侧
	for (int i = 0; i < (int)_m_ndBonusLabels.size() && i < kBonusMaxCount; i++) {
		Boo::Node2D* labelNode = _m_ndBonusLabels[i];
		Boo::Node2D* valueNode = _m_ndBonusValues[i];
		Boo::UIBMFontText* labelText = dynamic_cast<Boo::UIBMFontText*>(labelNode ? labelNode->getComponent("UIBMFontText") : nullptr);
		Boo::UIBMFontText* valueText = dynamic_cast<Boo::UIBMFontText*>(valueNode ? valueNode->getComponent("UIBMFontText") : nullptr);

		const bool has = (i < count);
		if (labelNode) labelNode->setActive(has);
		if (valueNode) valueNode->setActive(has);
		if (!has || !labelText || !valueText) continue;

		char buf[16];
		snprintf(buf, sizeof(buf), "%+ld%%", std::lround(values[i] * 100.0));
		labelText->setText(labels[i]);
		valueText->setText(buf);

        // Double the original visible edge gap, rather than the center-to-center gap.
        float nameBottom=0,nameTop=0,labelBottom=0,labelTop=0,valueBottom=0,valueTop=0;
        auto* nameText=dynamic_cast<Boo::UIBMFontText*>(_m_ndWeaponName->getComponent("UIBMFontText"));
        if (glyphVerticalBounds(nameText,nameBottom,nameTop) &&
            glyphVerticalBounds(labelText,labelBottom,labelTop) &&
            glyphVerticalBounds(valueText,valueBottom,valueTop)) {
            const float bonusTop=std::max(labelTop,valueTop);
            const float nameEdge=_m_ndWeaponName->getPosition().getY()+nameBottom;
            const float originalGap=std::max(0.0f,nameEdge-(kBonusRowTop+bonusTop));
            const float firstRowY=nameEdge-2.0f*originalGap-bonusTop;
            const float y=firstRowY-(i/2)*kBonusRowSpacing;
            labelNode->setPosition(labelNode->getPosition().getX(),y,0);
            valueNode->setPosition(valueNode->getPosition().getX(),y,0);
            if (i==0 && _m_ndUnlockInfo) _m_ndUnlockInfo->setPosition(0,kUnlockTop+firstRowY-kBonusRowTop,0);
        }
		// 标签左对齐列首(文本按节点中心渲染,中心=列首+半宽)
		const int col = i % 2;
		float leftX = kInfoLeftX;
        if (col == 1) {
            auto* previous = _m_ndBonusValues[i - 1];
            auto* previousText = dynamic_cast<Boo::UIBMFontText*>(previous->getComponent("UIBMFontText"));
            float width = 0.0f, height = 0.0f;
            if (previousText && previousText->getBMFont()) {
                Boo::BMFontManager::getInstance()->getTextSize(previousText->getText(),
                    previousText->getSize(), previousText->getLineHeight(), previousText->getBMFont(), width, height);
            }
            leftX = previous->getPosition().getX() + width * 0.5f + 10.0f;
        }
        layoutTextLeft(labelNode, labelText, leftX);
		// 数值紧挨标签右侧
		layoutValueAfterLabel(labelNode, valueNode);
	}
}

// 切换预览武器(点击item,只预览不装备)：更新预览区与列表选中态
void PopupWeapon::_previewWeapon(int weaponId)
{
	if (GlobalConfig::getWeaponConfig(weaponId) == nullptr) return;
	Boo::audioManager->playSound("audios/button.mp3");
	if (weaponId == _m_previewWeaponId) return;
	_m_previewWeaponId = weaponId;
	_refreshPreview();
	_refreshItems();
}

// 装备武器：写回weapon_use并刷新,触发回调(外部刷新加成/战力)
void PopupWeapon::_useWeapon(int weaponId)
{
    if(!GlobalData::isWeaponUnlocked(weaponId)) {
        Boo::audioManager->playSound("audios/button.mp3");
        const bool success=GlobalData::tryUnlockWeapon(weaponId);
        if(_m_onToast) _m_onToast(success?"武器解锁成功": "武器碎片或金币不足");
        _refreshPreview();_refreshItems();
        if(success && _m_onWeaponUsed) _m_onWeaponUsed(GlobalData::playerWeaponId);
        return;
    }

	if (GlobalConfig::getWeaponConfig(weaponId) == nullptr) return;

	Boo::audioManager->playSound("audios/button.mp3");

	// 装备(写回本地缓存 weapon_use)
	if (weaponId != GlobalData::playerWeaponId) {
		GlobalData::saveWeaponUse(weaponId);
		LOGI("[TowersRising:PopupWeapon]::use weapon %d", GlobalData::playerWeaponId);
	}

	// 刷新预览与列表元素
	_refreshPreview();
	_refreshItems();
    if(_m_ndUsedStamp) {
        _m_ndUsedStamp->setActive(true);
        _m_ndUsedStamp->setScale(10.0f,10.0f,1.0f);
        _m_ndUsedStamp->setPosition(300.0f,400.0f,0.0f);
        _m_stampTime=0.0f;
        _m_stampAnimating=true;
    }


	if (_m_onWeaponUsed) {
		_m_onWeaponUsed(GlobalData::playerWeaponId);
	}
}

// =========================================================================
// panel动画：show 当前->1.0，hide 当前->0.5(结束后隐藏节点)
// =========================================================================

void PopupWeapon::_updatePanelAnim(float deltaTime)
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

// Attribute label is a tinted empty frame with independent icon and font nodes.
void PopupWeapon::_createAttributeTag()
{
    _m_ndAttributeTag = new Boo::Node2D("AttributeTag");
    _m_ndContent->addChild(_m_ndAttributeTag);
    _m_ndAttributeTag->setAnchor(0.5f, 0.5f);
    _m_ndAttributeTag->setSize(26, kAttributeTagHeight);
    _m_ndAttributeTag->setScale(kAttributeTagScale, kAttributeTagScale, 1.0f);
    auto* border = dynamic_cast<Boo::UISprite*>(_m_ndAttributeTag->addComponent("UISprite"));
    border->setSizeMode(Boo::ESizeMode::Custom);
    SpriteResource::apply(border, "images/home/home-atlas.atlas#weapon-attribute-frame.png", true);

    // Two local pixels become three screen pixels at the tag's 1.5x scale.
    struct Edge { const char* name; float x, y, w, h; };
    const Edge edges[] = {
        {"Top", 0, 38.5f, 26, 2}, {"Bottom", 0, -38.5f, 26, 2},
        {"Left", -12, 0, 2, 79}, {"Right", 12, 0, 2, 79}
    };
    for (const auto& edge : edges) {
        auto* node = new Boo::Node2D(edge.name);
        _m_ndAttributeTag->addChild(node);
        node->setAnchor(0.5f, 0.5f);
        node->setPosition(edge.x, edge.y, 0);
        node->setSize(edge.w, edge.h);
        auto* sprite = static_cast<Boo::UISprite*>(node->addComponent("UISprite"));
        sprite->setSizeMode(Boo::ESizeMode::Custom);
        SpriteResource::apply(sprite, Boo::AssetBuiltinTexture::Default);
    }
    auto* icon = new Boo::Node2D("Icon");
    _m_ndAttributeTag->addChild(icon);
    icon->setAnchor(0.5f, 0.5f);
    icon->setPosition(0, 27, 0);
    icon->setSize(19, 19);
    auto* sprite = dynamic_cast<Boo::UISprite*>(icon->addComponent("UISprite"));
    sprite->setSizeMode(Boo::ESizeMode::Custom);

    for (const auto& name : {"Element", "Separator", "Effect"}) {
        auto* node = new Boo::Node2D(name);
        _m_ndAttributeTag->addChild(node);
        node->setAnchor(0.5f, 0.5f);
        auto* text = dynamic_cast<Boo::UIBMFontText*>(node->addComponent("UIBMFontText"));
        text->setBMFont("fonts/ink.fnt");
        text->setSize(14);
        text->setLineHeight(15);
        text->setColor(TextColors::Normal);
    }
    _m_ndAttributeTag->getChildByName("Element")->setPosition(0, 10, 0);
    _m_ndAttributeTag->getChildByName("Separator")->setPosition(0, -1, 0);
    _m_ndAttributeTag->getChildByName("Effect")->setPosition(0, -23, 0);
}

void PopupWeapon::_refreshAttributeTag(const WeaponConfig* config)
{
    const auto* buff = config ? GlobalConfig::getBuffConfig(config->buffId) : nullptr;
    _m_ndAttributeTag->setActive(buff != nullptr);
    if (!buff) return;
    const char* iconName = nullptr;
    switch (config->buffId) {
    case kBuffIdBurn: iconName = "fire"; break;
    case kBuffIdSlow: iconName = "earth"; break;
    case kBuffIdLightning: iconName = "lightning"; break;
    case kBuffIdCrit: iconName = "metal"; break;
    case kBuffIdLeech: iconName = "wood"; break;
    case kBuffIdPurify: iconName = "water"; break;
    case kBuffIdWind: iconName = "wind"; break;
    default: _m_ndAttributeTag->setActive(false); return;
    }
    float r, g, b;
    getAttrEffectColor(config->buffId, r, g, b);
    auto* border = dynamic_cast<Boo::UISprite*>(_m_ndAttributeTag->getComponent("UISprite"));
    border->setColor(r, g, b, 1);
    for (const auto* edge : {"Top", "Bottom", "Left", "Right"}) {
        auto* sprite = static_cast<Boo::UISprite*>(
            _m_ndAttributeTag->getChildByName(edge)->getComponent("UISprite"));
        sprite->setColor(r, g, b, 1);
    }
    auto* icon = dynamic_cast<Boo::UISprite*>(_m_ndAttributeTag->getChildByName("Icon")->getComponent("UISprite"));
    SpriteResource::apply(icon, std::string("images/icons/icons-atlas.atlas#icon-") + iconName + ".png", true);

    const auto open = buff->name.find('(');
    const auto close = buff->name.find(')', open);
    const auto element = open != std::string::npos && close != std::string::npos
        ? buff->name.substr(open + 1, close - open - 1) : "";
    const auto effect = buff->name.substr(0, open);
    std::string vertical;
    for (std::size_t i = 0; i < effect.size();) {
        const unsigned char lead = effect[i];
        const std::size_t length = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        if (!vertical.empty()) vertical += "\n";
        vertical += effect.substr(i, length);
        i += length;
    }
    auto setText = [this](const char* name, const std::string& value) {
        auto* text = dynamic_cast<Boo::UIBMFontText*>(_m_ndAttributeTag->getChildByName(name)->getComponent("UIBMFontText"));
        text->setText(value);
        return text;
    };
    setText("Element", element);
    setText("Effect", vertical);
    setText("Separator", "·")->setColor(r, g, b, 1);
    // Place the tag's lower edge 50 pixels below the rotated weapon preview.
    constexpr float angle = 50.0f * 3.14159265f / 180.0f;
    const float bowWidth = config->height > 0 ? 170 * config->width / config->height : 52;
    const float bowHalfHeight = (std::abs(std::sin(angle)) * bowWidth + std::abs(std::cos(angle)) * 170) * 0.5f;
    const float arrowHalfHeight = config->skill.isFrame == 0 && !config->skill.frameRes.empty()
        ? (std::abs(std::sin(angle)) * 170 + std::abs(std::cos(angle)) * 28) * 0.5f : 0;
    const float bottom = 172 - std::max(bowHalfHeight, arrowHalfHeight);
    _m_ndAttributeTag->setPosition(-55, bottom - 50.0f + kAttributeTagHeight * kAttributeTagScale * 0.5f, 0);
}
