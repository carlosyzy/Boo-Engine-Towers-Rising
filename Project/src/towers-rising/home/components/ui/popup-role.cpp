#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "popup-role.h"
#include <algorithm>
#include <cmath>
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/font/bmfont-manager.h"
#include "core/util/fmt-util.h"
#include "core/components/ui/ui-button.h"
#include "core/components/ui/ui-input-event-intercept.h"
#include "../../../core/components/ui-frame-animation.h"
#include "../../../global/global-config.h"
#include "../../../global/global-data.h"

// panel尺寸保持原设计，底板统一使用popup-panel-0.png并由bg节点适配。
static const float kPanelWidth = 664.0f;
static const float kPanelHeight = 824.0f;
// Stamp lands beside the right knee in the role preview.
static constexpr float kUsedStampX = 128.0f;
static constexpr float kUsedStampY = -45.0f;

PopupRole::PopupRole(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_ndMask(nullptr)
	, _m_ndPanel(nullptr)
	, _m_ndBg(nullptr)
	, _m_ndContent(nullptr)
	, _m_ndTitleBar(nullptr)
	, _m_ndTitle(nullptr)
	, _m_ndClose(nullptr)
	, _m_ndRowMove(nullptr)
	, _m_ndRowHp(nullptr)
	, _m_ndArrowLeft(nullptr)
	, _m_ndArrowRight(nullptr)
	, _m_ndLock(nullptr)
	, _m_ndFragInfo(nullptr)
	, _m_ndGoldCost(nullptr)
	, _m_ndBtnUse(nullptr)
	, _m_ndBtnUseText(nullptr)
	, _m_displayRoleId(-1)
	, _m_isUnlockMode(false)
	, _m_onRoleUsed(nullptr)
	, _m_onToast(nullptr)
	, _m_onRoleUnlocked(nullptr)
	, _m_isAnimating(false)
	, _m_isHiding(false)
	, _m_animTime(0.0f)
	, _m_animDuration(0.15f)
	, _m_animFromScale(0.5f)
	, _m_animToScale(1.0f)
{
}

PopupRole::~PopupRole() {}

void PopupRole::OnAwake()
{
	_createMask();
	_createPanel();
	// 不播动画，首次show时弹出
}

void PopupRole::OnEnable() {}

void PopupRole::Update(float deltaTime)
{
	_updatePanelAnim(deltaTime);
    if (_m_stampAnimating && _m_ndUsedStamp) {
        // Wait until the atlas is ready so the full 10 -> 1 impact is visible.
        if (SpriteResource::ready("images/home/home-atlas.atlas#weapon-used-stamp-round.png")) {
            _m_stampTime += deltaTime;
            constexpr float windup=0.08f, strike=0.24f, settle=0.30f;
            if (_m_stampTime < windup) {
                // A brief hold makes the subsequent accelerating strike readable.
                _m_ndUsedStamp->setPosition(300.0f,400.0f,0.0f);
                _m_ndUsedStamp->setScale(10.0f,10.0f,1.0f);
            } else if (_m_stampTime < windup+strike) {
                const float t=(_m_stampTime-windup)/strike;
                const float fall=t*t*t*t; // ease-in quartic: fastest just before impact
                const float scale=10.0f-9.0f*fall;
                _m_ndUsedStamp->setPosition(300.0f+(kUsedStampX-300.0f)*fall,400.0f+(kUsedStampY-400.0f)*fall,0.0f);
                _m_ndUsedStamp->setScale(scale,scale,1.0f);
            } else {
                const float t=std::min(1.0f,(_m_stampTime-windup-strike)/settle);
                // Hard contact with a uniform rebound, preserving the circular stamp.
                const float envelope=(1.0f-t)*(1.0f-t)*(1.0f-t);
                const float bounce=std::cos(t*15.707963f)*envelope;
                _m_ndUsedStamp->setPosition(kUsedStampX,kUsedStampY,0.0f);
                const float scale=1.0f-0.08f*bounce;
                _m_ndUsedStamp->setScale(scale,scale,1.0f);

                if(t>=1.0f) {
                    _m_stampAnimating=false;
                    _m_ndUsedStamp->setScale(1.0f,1.0f,1.0f);

                }
            }
        }
    }
}

void PopupRole::LateUpdate(float deltaTime) {}

void PopupRole::OnDisable() {}

void PopupRole::OnDestroy()
{
}

void PopupRole::show()
{
	// 浏览角色重置为当前使用的角色
	_m_displayRoleId = GlobalData::playerRoleId;

	// 刷新加成数值与角色动画(浏览角色)
	_refreshRoleInfo();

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

// 刷新加成数值与角色动画(按_m_displayRoleId浏览角色)
void PopupRole::_refreshRoleInfo()
{
	// 刷新6个加成数值(取Player表加成字段，浏览角色)
	const CombatPlayerConfig* config = GlobalConfig::getCombatPlayerConfig(_m_displayRoleId);
	if (config) {
		_setRowValue("RowMove", config->moveSpeedAdd, config->attackAdd, config->dodgeAdd);
		_setRowValue("RowHp", config->hpAdd, config->attackSpeedAdd, config->critAdd);
	}

	// 刷新角色名字(RoleAnim正下方)
	if (config) {
		Boo::Node2D* roleNameNode = dynamic_cast<Boo::Node2D*>(_m_ndContent ? _m_ndContent->getChildByName("RoleName") : nullptr);
		Boo::UIBMFontText* roleNameText = dynamic_cast<Boo::UIBMFontText*>(roleNameNode ? roleNameNode->getComponent("UIBMFontText") : nullptr);
		if (roleNameText) {
			roleNameText->setText(config->name);
		}
	}

	// 角色序列帧动画：读Player表待机帧(目录+数量+间隔)，循环播放
	// 帧图片不在启动预载列表：每次打开弹窗/切换角色时，playAsync先异步加载角色图集再激活动画
	Boo::Node2D* roleAnimNode = dynamic_cast<Boo::Node2D*>(_m_ndContent ? _m_ndContent->getChildByName("RoleAnim") : nullptr);
	UIFrameAnimation* frameAnim = dynamic_cast<UIFrameAnimation*>(roleAnimNode ? roleAnimNode->getComponent("UIFrameAnimation") : nullptr);
	if (frameAnim) {
		if (config && config->frameIdleNum > 0 && !config->frameIdleRes.empty()) {
			std::vector<std::string> frames;
			_buildFrameList(config->frameIdleRes, config->frameIdleNum, frames);
			float interval = config->frameIdleInterval > 0.0f ? config->frameIdleInterval : 0.15f;
			if (config->frameIdleRes.find('#') != std::string::npos) {
				frameAnim->playAsync(interval, SpriteResource::assetPath(config->frameIdleRes), frames, true);
			} else {
				frameAnim->playAsync(interval, frames, true);
			}
		}
	}

	// 刷新锁/碎片进度与按钮状态(先刷新解锁模式，再刷新按钮文案)
	_refreshLockState();
	_refreshUseButton();
}

void PopupRole::hide()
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

void PopupRole::_createMask()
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
// 面板创建(含bg/标题栏/关闭按钮/两行信息条/角色动画)
// =========================================================================

void PopupRole::_createPanel()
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

	// bg：panel第一个子节点，底板(角色底板图，尺寸=图片像素)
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

	// Title：标题文字"角色"(fs75,#282820)
	_m_ndTitle = new Boo::Node2D("Title");
	_m_ndTitleBar->addChild(_m_ndTitle);
	_m_ndTitle->setPosition(0.0f, 313.0f, 0.0f);
	_m_ndTitle->setSize(240.0f, 100.0f);
	_m_ndTitle->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* titleText = dynamic_cast<Boo::UIBMFontText*>(_m_ndTitle->addComponent("UIBMFontText"));
	if (titleText) {
		// titleText->setMaterial("shader/ui.mtl");
		titleText->setBMFont("fonts/ink.fnt");
		titleText->setSize(76);
		titleText->setLineHeight(76);
		titleText->setColor(TextColors::Normal);
		titleText->setText("角色");
	}

	// Content：panel第三个子节点，内容区容器(@(0,0)与panel同尺寸，子节点直接用panel局部坐标)
	_m_ndContent = new Boo::Node2D("Content");
	_m_ndPanel->addChild(_m_ndContent);
	_m_ndContent->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndContent->setSize(kPanelWidth, kPanelHeight);
	_m_ndContent->setAnchor(0.5f, 0.5f);

	// BtnClose：关闭按钮(BtnClose.png圆底红X图，中心点位于弹窗panel右上角)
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

	// 信息条1(移速/战力/闪避率加成)与信息条2(血量/攻速/暴击率加成)：panel局部坐标
	_m_ndRowMove = new Boo::Node2D("RowMove");
	_createBonusRow(_m_ndRowMove, "RowMove", -226.5f, "移速加成", "战力加成", "闪避率加成");

	_m_ndRowHp = new Boo::Node2D("RowHp");
	_createBonusRow(_m_ndRowHp, "RowHp", -308.5f, "血量加成", "攻速加成", "暴击率加成");

	// StageDecoration：角色展示台(设计新增，必须渲染在RoleAnim之下，故先创建)
	Boo::Node2D* stageNode = new Boo::Node2D("StageDecoration");
	_m_ndContent->addChild(stageNode);
	stageNode->setPosition(4.0f, 33.5f, 0.0f);
	// 半月背景图片400x320，显示宽度536，高度等比缩放。
	stageNode->setSize(536.0f, 536.0f * 320.0f / 400.0f);
	stageNode->setAnchor(0.5f, 0.5f);
	Boo::UISprite* stageSprite = dynamic_cast<Boo::UISprite*>(stageNode->addComponent("UISprite"));
	if (stageSprite) {
		// stageSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(stageSprite, "images/home/popup-role-stage.png", true);
	}

	// RoleAnim：角色序列帧动画节点(297.8x397.1的宽高各减少10%，先挂UISprite再挂帧动画组件，show中play待机帧)
	Boo::Node2D* roleAnimNode = new Boo::Node2D("RoleAnim");
	_m_ndContent->addChild(roleAnimNode);
	roleAnimNode->setPosition(3.0f, 61.0f, 0.0f); // 上移20px
	roleAnimNode->setSize(268.02f, 357.39f);
	roleAnimNode->setAnchor(0.5f, 0.5f);
	Boo::UISprite* roleAnimSprite = dynamic_cast<Boo::UISprite*>(roleAnimNode->addComponent("UISprite"));
	if (roleAnimSprite) {
		roleAnimSprite->setSizeMode(Boo::ESizeMode::Custom);
	}
	roleAnimNode->addComponent("UIFrameAnimation");

	// RoleName：角色名字(RoleAnim正下方，fs41纯黑)
	Boo::Node2D* roleNameNode = new Boo::Node2D("RoleName");
	_m_ndContent->addChild(roleNameNode);
	roleNameNode->setPosition(3.0f, -164.0f, 0.0f); // RoleAnim下方，上移8px
	roleNameNode->setSize(340.0f, 65.0f);
	roleNameNode->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* roleNameText = dynamic_cast<Boo::UIBMFontText*>(roleNameNode->addComponent("UIBMFontText"));
	if (roleNameText) {
		// roleNameText->setMaterial("shader/ui.mtl");
		roleNameText->setBMFont("fonts/ink.fnt");
		roleNameText->setSize(50);
		roleNameText->setLineHeight(50);
		roleNameText->setColor(TextColors::Normal);
		roleNameText->setText("");
	}

	// 左右翻页按钮(切换角色)
	_createArrowButtons();

	// 锁图标与使用按钮(右侧)
	_createLockAndUseButton();
}

// 创建左右翻页按钮：arrow-left/right.png(64x64)，位于展示台两侧，点击切换上一个/下一个角色
void PopupRole::_createArrowButtons()
{
	if (!_m_ndContent) return;

	const struct { const char* name; const char* texture; float x; int dir; } arrows[] = {
		{"BtnArrowLeft",  "images/home/home-atlas.atlas#arrow-left.png",  -248.0f, -1},
		{"BtnArrowRight", "images/home/home-atlas.atlas#arrow-right.png",  254.0f,  1},
	};

	for (const auto& a : arrows) {
		Boo::Node2D* arrowNode = new Boo::Node2D(a.name);
		_m_ndContent->addChild(arrowNode);
		arrowNode->setPosition(a.x, 41.0f, 0.0f); // 与RoleAnim同高(展示台垂直居中)
		arrowNode->setSize(64.0f, 64.0f);
		arrowNode->setAnchor(0.5f, 0.5f);

		Boo::UISprite* arrowSprite = dynamic_cast<Boo::UISprite*>(arrowNode->addComponent("UISprite"));
		if (arrowSprite) {
			// arrowSprite->setMaterial("shader/ui.mtl");
			SpriteResource::apply(arrowSprite, a.texture, true);
		}

		arrowNode->addComponent("UIButton");
		Boo::UIButton* arrowBtn = dynamic_cast<Boo::UIButton*>(arrowNode->getComponent("UIButton"));
		arrowBtn->setType(Boo::EUIButtonType::Scale);
		if (arrowBtn) {
			arrowBtn->setOnClickListener([this, dir = a.dir](Boo::FNodeTouchEvent& event) {
				Boo::audioManager->playSound("audios/button.mp3");
				_switchRole(dir);
			});
		}

		if (a.dir == -1) {
			_m_ndArrowLeft = arrowNode;
		} else {
			_m_ndArrowRight = arrowNode;
		}
	}
}

// 翻页切换角色：dir=-1上一个/1下一个，仅切换浏览角色(不写回GameData::playerRoleId，由使用按钮确认)
void PopupRole::_switchRole(int dir)
{
	const std::vector<int>& roleIds = GlobalConfig::getAllPlayerIds();
	if (roleIds.empty()) return;

	// 找当前浏览角色下标(不在列表则视为第0个)
	int index = 0;
	for (size_t i = 0; i < roleIds.size(); i++) {
		if (roleIds[i] == _m_displayRoleId) {
			index = (int)i;
			break;
		}
	}

	// 循环翻页
	int count = (int)roleIds.size();
	index = ((index + dir) % count + count) % count;
	_m_displayRoleId = roleIds[index];
	LOGI("[TowersRising:PopupRole]::browse role %d", _m_displayRoleId);

	_refreshRoleInfo();
}

// 创建锁图标与使用按钮：锁位于角色头部高度右侧边缘(未解锁显示,解锁隐藏)，
// 使用按钮位于角色脚部高度右侧边缘(浏览角色==使用角色显示"已使用"灰图,否则"使用"红图同任务可领取)
void PopupRole::_createLockAndUseButton()
{
	if (!_m_ndContent) return;

	// Lock：锁图标(lock-closed.png 128x128，显示64x64)，角色头部高度右侧边缘
	_m_ndLock = new Boo::Node2D("Lock");
	_m_ndContent->addChild(_m_ndLock);
	_m_ndLock->setPosition(238.0f, 215.0f, 0.0f); // RoleAnim头部高度(顶部y≈250)
	_m_ndLock->setSize(64.0f, 64.0f);
	_m_ndLock->setAnchor(0.5f, 0.5f);
	Boo::UISprite* lockSprite = dynamic_cast<Boo::UISprite*>(_m_ndLock->addComponent("UISprite"));
	if (lockSprite) {
		// lockSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(lockSprite, "images/home/home-atlas.atlas#lock-closed.png", true);
	}

	// BtnUse：使用按钮(98.4x52.5，底图同任务领取按钮)，角色脚部高度右侧边缘
	_m_ndBtnUse = new Boo::Node2D("BtnUse");
	_m_ndContent->addChild(_m_ndBtnUse);
	_m_ndBtnUse->setPosition(212.8f, -150.0f, 0.0f); // RoleAnim脚部高度(底部y≈-168)，左移半个按钮宽(49.2)
	_m_ndBtnUse->setSize(98.4f, 52.5f);
	_m_ndBtnUse->setAnchor(0.5f, 0.5f);
	Boo::UISprite* useSprite = dynamic_cast<Boo::UISprite*>(_m_ndBtnUse->addComponent("UISprite"));
	if (useSprite) {
		// useSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(useSprite, "images/home/home-atlas.atlas#popup-btn-claim.png", true);
	}

	// 按钮文字(同任务领取按钮样式：fs38,#fff8eaff)
	_m_ndBtnUseText = new Boo::Node2D("Text");
	_m_ndBtnUse->addChild(_m_ndBtnUseText);
	_m_ndBtnUseText->setPosition(0.0f, 1.0f, 0.0f);
	_m_ndBtnUseText->setSize(135.0f, 60.0f);
	_m_ndBtnUseText->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* useText = dynamic_cast<Boo::UIBMFontText*>(_m_ndBtnUseText->addComponent("UIBMFontText"));
	if (useText) {
		// useText->setMaterial("shader/ui.mtl");
		useText->setBMFont("fonts/ink.fnt");
		useText->setSize(38);
		useText->setLineHeight(38);
		useText->setColor(TextColors::White);
		useText->setText("使用");
	}

	// 点击按钮：解锁模式下扣金币与碎片解锁当前浏览角色；否则绑定使用角色
	_m_ndBtnUse->addComponent("UIButton");
	Boo::UIButton* useBtn = dynamic_cast<Boo::UIButton*>(_m_ndBtnUse->getComponent("UIButton"));
	useBtn->setType(Boo::EUIButtonType::Scale);
	if (useBtn) {
		useBtn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			if (_m_isUnlockMode) {
				_tryUnlockRole();
				return;
			}
			if (_m_displayRoleId != GlobalData::playerRoleId) {
				Boo::audioManager->playSound("audios/button.mp3");
				// 绑定使用角色并写入本地缓存 role_use
				GlobalData::saveRoleUse(_m_displayRoleId);
				LOGI("[TowersRising:PopupRole]::use role %d", GlobalData::playerRoleId);
				_refreshLockState();
				_refreshUseButton();
				_m_stampTime = 0;
				_m_stampAnimating = true;
				if (_m_onRoleUsed) {
					_m_onRoleUsed(GlobalData::playerRoleId);
				}
			}
		});
	}

	// 碎片进度与金币消耗节点
    _m_ndUsedStamp = new Boo::Node2D("UsedStamp");
    _m_ndContent->addChild(_m_ndUsedStamp);
    _m_ndUsedStamp->setAnchor(0.5f,0.5f);
    _m_ndUsedStamp->setSize(160.0f,160.0f);
    _m_ndUsedStamp->setEulerAngles(0.0f,0.0f,-25.0f);
    _m_ndUsedStamp->setPosition(kUsedStampX,kUsedStampY,0.0f);
    auto* stampSprite=dynamic_cast<Boo::UISprite*>(_m_ndUsedStamp->addComponent("UISprite"));
    stampSprite->setSizeMode(Boo::ESizeMode::Custom);
    SpriteResource::apply(stampSprite,"images/home/home-atlas.atlas#weapon-used-stamp-round.png",true);
    _m_ndUsedStamp->setActive(false);
	_createUnlockNodes();
}

// BMFont文本以节点位置为中心渲染(锚点无效)：
// 文本节点中心 = 参照右缘(图标右缘或标签右缘) + 间隙 + 文本实测半宽
static void layoutTextAfter(Boo::Node2D* textNode, Boo::UIBMFontText* text, float refRightX, float gap)
{
	if (!textNode || !text || !text->getBMFont()) return;
	float w = 0.0f, h = 0.0f;
	Boo::BMFontManager::getInstance()->getTextSize(
		text->getText(), text->getSize(), text->getLineHeight(), text->getBMFont(), w, h);
	if (w <= 0.0f) return;
	textNode->setPosition(refRightX + gap + w * 0.5f, textNode->getPosition().getY(), 0.0f);
}

// 加成行数值紧挨标签右侧：标签按节点中心渲染，右缘=标签中心+标签半宽
static void layoutValueAfterLabel(Boo::Node2D* row, const std::string& labelName, const std::string& valueName)
{
	auto* labelNode = dynamic_cast<Boo::Node2D*>(row ? row->getChildByName(labelName) : nullptr);
	auto* valueNode = dynamic_cast<Boo::Node2D*>(row ? row->getChildByName(valueName) : nullptr);
	auto* labelText = dynamic_cast<Boo::UIBMFontText*>(labelNode ? labelNode->getComponent("UIBMFontText") : nullptr);
	auto* valueText = dynamic_cast<Boo::UIBMFontText*>(valueNode ? valueNode->getComponent("UIBMFontText") : nullptr);
	if (!labelNode || !valueNode || !labelText || !labelText->getBMFont()) return;
	float lw = 0.0f, lh = 0.0f;
	Boo::BMFontManager::getInstance()->getTextSize(
		labelText->getText(), labelText->getSize(), labelText->getLineHeight(), labelText->getBMFont(), lw, lh);
	if (lw <= 0.0f) return;
	layoutTextAfter(valueNode, valueText, labelNode->getPosition().getX() + lw * 0.5f, 4.0f);
}

// 创建碎片进度与金币消耗节点：
// FragInfo：未解锁时显示在锁图标下方(碎片图标 + 已有/需要)
// GoldCost：未解锁时显示在锁图标下方(金币图标 + 金币数量)
void PopupRole::_createUnlockNodes()
{
	if (!_m_ndContent) return;

	// FragInfo：锁图标(Lock中心y=215,半高32,下缘y=183)下方，图标52x52+文本fs38
	_m_ndFragInfo = new Boo::Node2D("FragInfo");
	_m_ndContent->addChild(_m_ndFragInfo);
	_m_ndFragInfo->setPosition(206.0f, 95.0f, 0.0f);
	_m_ndFragInfo->setSize(120.0f, 52.0f);
	_m_ndFragInfo->setAnchor(0.5f, 0.5f);

	// 碎片图标(frag-<roleId>.png，show中按浏览角色刷新，原图200x200显示52x52)
	Boo::Node2D* fragIconNode = new Boo::Node2D("FragIcon");
	_m_ndFragInfo->addChild(fragIconNode);
	fragIconNode->setPosition(-32.0f, 0.0f, 0.0f);
	fragIconNode->setSize(52.0f, 52.0f);
	fragIconNode->setAnchor(0.5f, 0.5f);
	Boo::UISprite* fragSprite = dynamic_cast<Boo::UISprite*>(fragIconNode->addComponent("UISprite"));
	if (fragSprite) {
		fragSprite->setSizeMode(Boo::ESizeMode::Custom);
		// fragSprite->setMaterial("shader/ui.mtl");
	}

	// 碎片数量文本"已有/需要"(fs38深红，左对齐紧挨图标)
	Boo::Node2D* fragTextNode = new Boo::Node2D("FragText");
	_m_ndFragInfo->addChild(fragTextNode);
	fragTextNode->setPosition(6.0f, 1.0f, 0.0f);
	fragTextNode->setSize(110.0f, 50.0f);
	fragTextNode->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* fragText = dynamic_cast<Boo::UIBMFontText*>(fragTextNode->addComponent("UIBMFontText"));
	if (fragText) {
		// fragText->setMaterial("shader/ui.mtl");
		fragText->setBMFont("fonts/ink.fnt");
		fragText->setSize(38);
		fragText->setLineHeight(38);
		fragText->setColor(TextColors::Positive);
		fragText->setText("0/0");
	}
	// 数量文本紧挨碎片图标右侧(图标右缘x=-6，BMFont按节点中心渲染需按半宽计算)
	layoutTextAfter(fragTextNode, fragText, -6.0f, 12.0f);

	// GoldCost：解锁按钮(BtnUse中心y=-150,半高26.25,上缘y=-124)上方，
	// 金币图标36x36 + 金币数量fs36(左对齐紧挨图标)
	_m_ndGoldCost = new Boo::Node2D("GoldCost");
	_m_ndContent->addChild(_m_ndGoldCost);
	_m_ndGoldCost->setPosition(205.0f, 151.0f, 0.0f);
	_m_ndGoldCost->setSize(120.0f, 40.0f);
	_m_ndGoldCost->setAnchor(0.5f, 0.5f);

	// 金币图标(icon-gold.png 200x200显示36x36)
	Boo::Node2D* goldIconNode = new Boo::Node2D("GoldIcon");
	_m_ndGoldCost->addChild(goldIconNode);
	goldIconNode->setPosition(-22.0f, 0.0f, 0.0f);
	goldIconNode->setSize(36.0f, 36.0f);
	goldIconNode->setAnchor(0.5f, 0.5f);
	Boo::UISprite* goldSprite = dynamic_cast<Boo::UISprite*>(goldIconNode->addComponent("UISprite"));
	if (goldSprite) {
		// goldSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(goldSprite, "images/icons/icons-atlas.atlas#icon-gold.png", true);
	}

	// 金币数量文本(fs36深红，左对齐紧挨图标)
	Boo::Node2D* goldTextNode = new Boo::Node2D("GoldText");
	_m_ndGoldCost->addChild(goldTextNode);
	goldTextNode->setPosition(0.0f, 1.0f, 0.0f);
	goldTextNode->setSize(100.0f, 45.0f);
	goldTextNode->setAnchor(0.0f, 0.5f);
	Boo::UIBMFontText* goldText = dynamic_cast<Boo::UIBMFontText*>(goldTextNode->addComponent("UIBMFontText"));
	if (goldText) {
		// goldText->setMaterial("shader/ui.mtl");
		goldText->setBMFont("fonts/ink.fnt");
		goldText->setSize(36);
		goldText->setLineHeight(36);
		goldText->setColor(TextColors::Positive);
		goldText->setText("0");
	}
	// 数量文本紧挨金币图标右侧(图标右缘x=-4)
	layoutTextAfter(goldTextNode, goldText, -4.0f, 4.0f);
}

// 解锁当前浏览角色：碎片已足够的前提下扣金币与碎片并解锁(金币不足toast提示)
void PopupRole::_tryUnlockRole()
{
	const CombatPlayerConfig* config = GlobalConfig::getCombatPlayerConfig(_m_displayRoleId);
	if (!config) return;

	// 金币不足：提示并返回
	if (GlobalData::getPlayerGold() < config->unlockGold) {
		Boo::audioManager->playSound("audios/button.mp3");
		LOGI("[TowersRising:PopupRole]::unlock role %d failed, gold %d < %d",
			 _m_displayRoleId, GlobalData::getPlayerGold(), config->unlockGold);
		if (_m_onToast) {
			_m_onToast("金币不足");
		}
		return;
	}

	Boo::audioManager->playSound("audios/button.mp3");
	// 扣金币与碎片，写解锁状态
	if(!GlobalData::tryUnlockRole(_m_displayRoleId)) return;
	LOGI("[TowersRising:PopupRole]::unlock role %d, cost gold %d frag %d",
		 _m_displayRoleId, config->unlockGold, config->unlockFragment);

	// 解锁后按钮切换为"使用"状态
	_refreshLockState();
	_refreshUseButton();
	if (_m_onRoleUnlocked) {
		_m_onRoleUnlocked(_m_displayRoleId);
	}
}

// 金币和碎片数量按实际字宽对齐锁的右缘。
static void alignRequirement(Boo::Node2D* row, Boo::Node2D* label, Boo::UIBMFontText* text,
                             float iconRight, float gap, float y)
{
    if (!text || !text->getBMFont()) return;
    float width = 0, height = 0;
    Boo::BMFontManager::getInstance()->getTextSize(text->getText(), text->getSize(),
        text->getLineHeight(), text->getBMFont(), width, height);
    label->setPosition(iconRight + gap + width * 0.5f, 1, 0);
    row->setPosition(270 - iconRight - gap - width, y, 0);
}

void PopupRole::_refreshLockState()
{
	bool unlocked = GlobalData::isRoleUnlocked(_m_displayRoleId);
    _m_stampAnimating = false;
    _m_ndUsedStamp->setPosition(kUsedStampX,kUsedStampY,0);
    _m_ndUsedStamp->setScale(1,1,1);
    _m_ndUsedStamp->setActive(unlocked && _m_displayRoleId == GlobalData::playerRoleId);
	const CombatPlayerConfig* config = GlobalConfig::getCombatPlayerConfig(_m_displayRoleId);
	const int needFrag = config ? config->unlockFragment : 0;
	const int haveFrag = GlobalData::getRoleFragment(_m_displayRoleId);
	const bool fragEnough = haveFrag >= needFrag;

	// 解锁模式：未解锁且碎片足够时按钮点击走解锁逻辑
	_m_isUnlockMode = !unlocked && fragEnough;

	if (_m_ndLock) {
		_m_ndLock->setActive(!unlocked);
	}

	// 碎片进度：未解锁时显示，并按浏览角色刷新图标与"已有/需要"
	if (_m_ndFragInfo) {
		bool showFrag = !unlocked;
		_m_ndFragInfo->setActive(showFrag);
		if (showFrag) {
			Boo::Node2D* fragIconNode = dynamic_cast<Boo::Node2D*>(_m_ndFragInfo->getChildByName("FragIcon"));
			Boo::UISprite* fragSprite = dynamic_cast<Boo::UISprite*>(fragIconNode ? fragIconNode->getComponent("UISprite") : nullptr);
			if (fragSprite) {
				SpriteResource::apply(fragSprite, "images/icons/icons-atlas.atlas#frag-" + std::to_string(_m_displayRoleId) + ".png", true);
			}
			Boo::Node2D* fragTextNode = dynamic_cast<Boo::Node2D*>(_m_ndFragInfo->getChildByName("FragText"));
			Boo::UIBMFontText* fragText = dynamic_cast<Boo::UIBMFontText*>(fragTextNode ? fragTextNode->getComponent("UIBMFontText") : nullptr);
			if (fragText) {
				fragText->setText(std::to_string(haveFrag) + "/" + std::to_string(needFrag));
            }
            alignRequirement(_m_ndFragInfo, fragTextNode, fragText, -6, 12, 95);
		}
	}

	// 金币消耗：未解锁时显示在锁图标下方(金币图标+数量)
	if (_m_ndGoldCost) {
		bool showGold = !unlocked && config;
		_m_ndGoldCost->setActive(showGold);
		if (showGold) {
			Boo::Node2D* goldTextNode = dynamic_cast<Boo::Node2D*>(_m_ndGoldCost->getChildByName("GoldText"));
			Boo::UIBMFontText* goldText = dynamic_cast<Boo::UIBMFontText*>(goldTextNode ? goldTextNode->getComponent("UIBMFontText") : nullptr);
			if (goldText) {
				goldText->setText(std::to_string(-config->unlockGold));
			}
			// 数量文本变化后重排，紧挨金币图标右侧
			alignRequirement(_m_ndGoldCost, goldTextNode, goldText, -4, 4, 151);
		}
	}

	// 按钮：已解锁(使用)或未解锁但碎片足够(解锁)时显示
	if (_m_ndBtnUse) {
		_m_ndBtnUse->setActive(unlocked || fragEnough);
	}
}

// 刷新按钮：解锁模式 → 红图"解锁"；否则浏览角色==使用角色 → 灰图"已使用"，红图"使用"
void PopupRole::_refreshUseButton()
{
	if (!_m_ndBtnUse || !_m_ndBtnUseText) return;

	Boo::UISprite* useSprite = dynamic_cast<Boo::UISprite*>(_m_ndBtnUse->getComponent("UISprite"));
	Boo::UIBMFontText* useText = dynamic_cast<Boo::UIBMFontText*>(_m_ndBtnUseText->getComponent("UIBMFontText"));
	if (!useSprite || !useText) return;

	if (_m_isUnlockMode) {
		// 解锁模式：红图"解锁"
		SpriteResource::apply(useSprite, "images/home/home-atlas.atlas#popup-btn-claim.png", true);
		useText->setText("解锁");
        useText->setColor(TextColors::White);
		return;
	}

	bool inUse = (_m_displayRoleId == GlobalData::playerRoleId);
	SpriteResource::apply(useSprite, inUse ? "images/home/home-atlas.atlas#popup-btn-claim-gray.png" : "images/home/home-atlas.atlas#popup-btn-claim.png", true);
	useText->setText(inUse ? "已使用" : "使用");
    useText->setColor(inUse?TextColors::Normal:TextColors::White);
}

// 创建信息条：行底图(popup-role-row.png 536x73) + 三组[标签+数值](fs30，左对齐锚点)
void PopupRole::_createBonusRow(Boo::Node2D* parent, const std::string& name, float y,
                                const std::string& labelL, const std::string& labelM, const std::string& labelR)
{
	if (!parent) return;
	_m_ndContent->addChild(parent);
	parent->setPosition(4.0f, y, 0.0f);
	parent->setSize(536.0f, 73.0f);
	parent->setAnchor(0.5f, 0.5f);

	// 行底图(角色行底图)
	Boo::UISprite* rowSprite = dynamic_cast<Boo::UISprite*>(parent->addComponent("UISprite"));
	if (rowSprite) {
		// rowSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(rowSprite, "images/home/popup-role-row.png", true);
	}

	// 三列布局(行宽536)：标签@列首(整体右移30) + 数值=标签实测宽度+6间隙紧挨标签右侧显示
	// fs30下ink.fnt汉字xadvance=50缩放后20.8px/字，四字标签宽约83px(勿用固定偏移)
	const struct { const char* name; float x; } labelItems[] = {
		{"LabelL", -220.0f},
		{"LabelM", -50.0f},
		{"LabelR", 135.0f},
	};
	const std::string labelTexts[3] = {labelL, labelM, labelR};

	for (int i = 0; i < 3; i++) {
		Boo::Node2D* labelNode = new Boo::Node2D(labelItems[i].name);
		parent->addChild(labelNode);
		labelNode->setPosition(labelItems[i].x, 1.0f, 0.0f);
		labelNode->setSize(130.0f, 45.0f);
		labelNode->setAnchor(0.0f, 0.5f);
		Boo::UIBMFontText* labelText = dynamic_cast<Boo::UIBMFontText*>(labelNode->addComponent("UIBMFontText"));
		if (labelText) {
			// labelText->setMaterial("shader/ui.mtl");
			labelText->setBMFont("fonts/ink.fnt");
			labelText->setSize(30);
			labelText->setLineHeight(30);
			labelText->setColor(TextColors::Normal);
			labelText->setText(labelTexts[i]);
		}

		Boo::Node2D* valueNode = new Boo::Node2D("Value" + std::string(labelItems[i].name).substr(5));
		parent->addChild(valueNode);
		valueNode->setPosition(labelItems[i].x + 89.0f, 1.0f, 0.0f);
		valueNode->setSize(130.0f, 45.0f);
		valueNode->setAnchor(0.0f, 0.5f);
		Boo::UIBMFontText* valueText = dynamic_cast<Boo::UIBMFontText*>(valueNode->addComponent("UIBMFontText"));
		if (valueText) {
			// valueText->setMaterial("shader/ui.mtl");
			valueText->setBMFont("fonts/ink.fnt");
			valueText->setSize(30);
			valueText->setLineHeight(30);
			valueText->setColor(TextColors::Positive);
			valueText->setText("0%");
		}
		// 数值紧挨标签右侧(两者均按节点中心渲染，需按半宽计算)
		layoutValueAfterLabel(parent, labelItems[i].name, valueNode->getName());
	}
}

// 刷新一行数值：加成比例显示为整数百分比(四舍五入)
void PopupRole::_setRowValue(const std::string& rowName, float addL, float addM, float addR)
{
	Boo::Node2D* row = dynamic_cast<Boo::Node2D*>(_m_ndContent ? _m_ndContent->getChildByName(rowName) : nullptr);
	if (!row) return;

	const struct { const char* name; float add; } values[] = {
		{"ValueL", addL},
		{"ValueM", addM},
		{"ValueR", addR},
	};
	for (const auto& v : values) {
		Boo::Node2D* valueNode = dynamic_cast<Boo::Node2D*>(row->getChildByName(v.name));
		Boo::UIBMFontText* valueText = dynamic_cast<Boo::UIBMFontText*>(valueNode ? valueNode->getComponent("UIBMFontText") : nullptr);
		if (valueText) {
			char buf[16];
			snprintf(buf, sizeof(buf), "%d%%", (int)(v.add * 100.0f + 0.5f));
			valueText->setText(buf);
		}
		// 数值文本变化后重排，保持紧挨标签
		layoutValueAfterLabel(row, "Label" + std::string(v.name).substr(5), v.name);
	}
}

// 构建序列帧路径：base + "0.png" ~ base + "(count-1).png"
void PopupRole::_buildFrameList(const std::string& base, int count, std::vector<std::string>& out)
{
	out.clear();
	for (int i = 0; i < count; i++) {
		out.push_back(SpriteResource::frameName(SpriteResource::frame(base, i)));
	}
}

// =========================================================================
// panel动画：show 当前->1.0，hide 当前->0.5(结束后隐藏节点)
// =========================================================================

void PopupRole::_updatePanelAnim(float deltaTime)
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
