#include "../../../core/avatar-frame.h"
#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "popup-user-info.h"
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
#include "../../../global/global-data.h"
#include "../../../global/global-config.h"
#include <cstdio>
#include <cmath>

// panel尺寸保持原设计，底板统一使用popup-panel-0.png并由bg节点适配。
static const float kPanelWidth = 651.0f;
static const float kPanelHeight = 805.0f;

// 属性行内创建"标签+数值"文本组：左对齐锚点，标签纯黑fs36，数值深红fs36(数值show中刷新)
// 数值节点位置=标签实测宽度+6间隙，紧挨标签右侧显示(ink.fnt字宽按xadvance实测，勿用固定偏移)
static void createStatText(Boo::Node2D* parent, const char* name, float x, const char* label)
{
	Boo::Node2D* labelNode = new Boo::Node2D(std::string(name) + "Label");
	parent->addChild(labelNode);
	labelNode->setPosition(x, 0.0f, 0.0f);
	labelNode->setAnchor(0.0f, 0.5f);
	Boo::UIBMFontText* labelText = dynamic_cast<Boo::UIBMFontText*>(labelNode->addComponent("UIBMFontText"));
	if (labelText) {
		// labelText->setMaterial("shader/ui.mtl");
		labelText->setBMFont("fonts/ink.fnt");
		labelText->setSize(36);
		labelText->setLineHeight(36);
		labelText->setColor(TextColors::Normal);
		labelText->setText(label);
	}

	// 实测标签宽度：fs36下ink.fnt汉字xadvance=50缩放后25px/字，两字+冒号约56px
	float valueOffset = 62.0f; // 兜底：两字标签宽56+6间隙
	if (labelText && labelText->getBMFont()) {
		float labelWidth = 0.0f;
		float labelHeight = 0.0f;
		Boo::BMFontManager::getInstance()->getTextSize(
			Boo::FmtUtil::utf8_to_wstring(label), 36, 36, labelText->getBMFont(), labelWidth, labelHeight);
		if (labelWidth > 0.0f) {
			valueOffset = labelWidth + 6.0f;
		}
	}

	Boo::Node2D* valueNode = new Boo::Node2D(std::string(name) + "Value");
	parent->addChild(valueNode);
	valueNode->setPosition(x + valueOffset, 0.0f, 0.0f);
	valueNode->setAnchor(0.0f, 0.5f);
	Boo::UIBMFontText* valueText = dynamic_cast<Boo::UIBMFontText*>(valueNode->addComponent("UIBMFontText"));
	if (valueText) {
		// valueText->setMaterial("shader/ui.mtl");
		valueText->setBMFont("fonts/ink.fnt");
		valueText->setSize(36);
		valueText->setLineHeight(36);
		valueText->setColor(TextColors::Positive);
	}
}

PopupUserInfo::PopupUserInfo(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_ndMask(nullptr)
	, _m_ndPanel(nullptr)
	, _m_ndBg(nullptr)
	, _m_ndContent(nullptr)
	, _m_ndTitleBar(nullptr)
	, _m_ndTitle(nullptr)
	, _m_ndClose(nullptr)
	, _m_ndInfoArea(nullptr)
	, _m_ndRoleArea(nullptr)
	, _m_ndPowerArea(nullptr)
	, _m_ndAttrArea(nullptr)
	, _m_onTitleClick(nullptr)
	, _m_isAnimating(false)
	, _m_isHiding(false)
	, _m_animTime(0.0f)
	, _m_animDuration(0.15f)
	, _m_animFromScale(0.5f)
	, _m_animToScale(1.0f)
{
}

PopupUserInfo::~PopupUserInfo() {}

void PopupUserInfo::OnAwake()
{
	_createMask();
	_createPanel();
	// 不播动画，首次show时弹出
}

void PopupUserInfo::OnEnable() {}

void PopupUserInfo::Update(float deltaTime)
{
	_updatePanelAnim(deltaTime);
}

void PopupUserInfo::LateUpdate(float deltaTime) {}

void PopupUserInfo::OnDisable() {}

void PopupUserInfo::OnDestroy()
{
}

void PopupUserInfo::refreshStats()
{
	// 刷新加成记录后按加成后显示值展示(基础值×加成向上取整)
	GlobalData::refreshBonusRecords();

	// 等级文本：Lv.X(与主页LevelValue一致，playerLevel从0起显示+1)
	Boo::Node2D* levelValueNode = dynamic_cast<Boo::Node2D*>(_m_ndInfoArea ? _m_ndInfoArea->getChildByName("LevelValue") : nullptr);
	Boo::UIBMFontText* levelText = dynamic_cast<Boo::UIBMFontText*>(levelValueNode ? levelValueNode->getComponent("UIBMFontText") : nullptr);
	if (levelText) {
		levelText->setText("Lv." + std::to_string(GlobalData::getPlayerLevel() + 1));
	}

	// 金币文本
	Boo::Node2D* goldValueNode = dynamic_cast<Boo::Node2D*>(_m_ndInfoArea ? _m_ndInfoArea->getChildByName("GoldValue") : nullptr);
	Boo::UIBMFontText* goldText = dynamic_cast<Boo::UIBMFontText*>(goldValueNode ? goldValueNode->getComponent("UIBMFontText") : nullptr);
	if (goldText) {
		goldText->setText(std::to_string(GlobalData::getPlayerGold()));
	}

	// 属性行1数值：战力/生命/移速(基础值叠加所有加成后的最终值)
	Boo::Node2D* powerValueNode = dynamic_cast<Boo::Node2D*>(_m_ndPowerArea ? _m_ndPowerArea->getChildByName("PowerValue") : nullptr);
	Boo::UIBMFontText* powerText = dynamic_cast<Boo::UIBMFontText*>(powerValueNode ? powerValueNode->getComponent("UIBMFontText") : nullptr);
	if (powerText) {
		powerText->setText(std::to_string(GlobalData::getFinalCombatPower()));
	}
	Boo::Node2D* hpValueNode = dynamic_cast<Boo::Node2D*>(_m_ndPowerArea ? _m_ndPowerArea->getChildByName("HpValue") : nullptr);
	Boo::UIBMFontText* hpText = dynamic_cast<Boo::UIBMFontText*>(hpValueNode ? hpValueNode->getComponent("UIBMFontText") : nullptr);
	if (hpText) {
		hpText->setText(std::to_string(GlobalData::getFinalPlayerHp()));
	}
	Boo::Node2D* moveValueNode = dynamic_cast<Boo::Node2D*>(_m_ndPowerArea ? _m_ndPowerArea->getChildByName("MoveValue") : nullptr);
	Boo::UIBMFontText* moveText = dynamic_cast<Boo::UIBMFontText*>(moveValueNode ? moveValueNode->getComponent("UIBMFontText") : nullptr);
	if (moveText) {
		moveText->setText(std::to_string(GlobalData::getFinalMoveSpeed()));
	}

	// 属性行2数值：射速(最终CD秒)/闪避%/暴击%(基础概率+全部加成，概率百分比显示)
	Boo::Node2D* atkSpeedValueNode = dynamic_cast<Boo::Node2D*>(_m_ndAttrArea ? _m_ndAttrArea->getChildByName("AtkSpeedValue") : nullptr);
	Boo::UIBMFontText* atkSpeedText = dynamic_cast<Boo::UIBMFontText*>(atkSpeedValueNode ? atkSpeedValueNode->getComponent("UIBMFontText") : nullptr);
	if (atkSpeedText) {
		char buf[16];
		snprintf(buf, sizeof(buf), "%.1f", GlobalData::getFinalAttackCd());
		atkSpeedText->setText(buf);
	}
	Boo::Node2D* dodgeValueNode = dynamic_cast<Boo::Node2D*>(_m_ndAttrArea ? _m_ndAttrArea->getChildByName("DodgeValue") : nullptr);
	Boo::UIBMFontText* dodgeText = dynamic_cast<Boo::UIBMFontText*>(dodgeValueNode ? dodgeValueNode->getComponent("UIBMFontText") : nullptr);
	if (dodgeText) {
		char buf[16];
		snprintf(buf, sizeof(buf), "%.0f%%", GlobalData::getFinalDodge() * 100.0f);
		dodgeText->setText(buf);
	}
	Boo::Node2D* critValueNode = dynamic_cast<Boo::Node2D*>(_m_ndAttrArea ? _m_ndAttrArea->getChildByName("CritValue") : nullptr);
	Boo::UIBMFontText* critText = dynamic_cast<Boo::UIBMFontText*>(critValueNode ? critValueNode->getComponent("UIBMFontText") : nullptr);
	if (critText) {
		char buf[16];
		snprintf(buf, sizeof(buf), "%.0f%%", GlobalData::getFinalCrit() * 100.0f);
		critText->setText(buf);
	}

}

void PopupUserInfo::show()
{
    refreshStats();

	// 头像：按当前绑定角色读Player表icon(与主页UerInfo一致)，未配置时默认图
	Boo::Node2D* avatarNode = dynamic_cast<Boo::Node2D*>(_m_ndInfoArea ? _m_ndInfoArea->getChildByName("avatar") : nullptr);
	Boo::UISprite* avatarSprite = dynamic_cast<Boo::UISprite*>(avatarNode ? avatarNode->getComponent("UISprite") : nullptr);
	if (avatarSprite) {
		const CombatPlayerConfig* roleConfig = GlobalConfig::getCombatPlayerConfig(GlobalData::playerRoleId);
		if (roleConfig && !roleConfig->icon.empty()) {
			SpriteResource::apply(avatarSprite, roleConfig->icon, true); // 头像图标非预载，异步加载
		} else {
			SpriteResource::apply(avatarSprite, Boo::AssetBuiltinTexture::Default);
		}
	}

	// 角色序列帧动画：读Player表待机帧(目录+数量+间隔)，循环播放
	// 帧图片不在启动预载列表：playAsync先异步加载角色图集，完成后再激活动画
	Boo::Node2D* roleAnimNode = dynamic_cast<Boo::Node2D*>(_m_ndRoleArea ? _m_ndRoleArea->getChildByName("RoleAnim") : nullptr);
	UIFrameAnimation* frameAnim = dynamic_cast<UIFrameAnimation*>(roleAnimNode ? roleAnimNode->getComponent("UIFrameAnimation") : nullptr);
	if (frameAnim) {
		const CombatPlayerConfig* roleConfig = GlobalConfig::getCombatPlayerConfig(GlobalData::playerRoleId);
		if (roleConfig && roleConfig->frameIdleNum > 0 && !roleConfig->frameIdleRes.empty()) {
			std::vector<std::string> frames;
			_buildFrameList(roleConfig->frameIdleRes, roleConfig->frameIdleNum, frames);
			float interval = roleConfig->frameIdleInterval > 0.0f ? roleConfig->frameIdleInterval : 0.15f;
			if (roleConfig->frameIdleRes.find('#') != std::string::npos) {
				frameAnim->playAsync(interval, SpriteResource::assetPath(roleConfig->frameIdleRes), frames, true);
			} else {
				frameAnim->playAsync(interval, frames, true);
			}
		}
	}

	// 武器与配套技能箭：按当前使用武器读Weapon表刷新贴图(弓与箭配套)
	{
		const WeaponConfig* weaponConfig = GlobalConfig::getWeaponConfig(GlobalData::playerWeaponId);
		Boo::Node2D* weaponNode = dynamic_cast<Boo::Node2D*>(_m_ndRoleArea ? _m_ndRoleArea->getChildByName("Weapon") : nullptr);
		Boo::UISprite* weaponSprite = dynamic_cast<Boo::UISprite*>(weaponNode ? weaponNode->getComponent("UISprite") : nullptr);
		if (weaponSprite) {
			if (weaponConfig && !weaponConfig->frameIdleRes.empty()) {
				// 弓：按配表宽高比例定尺寸(高200不变,宽随比例,避免拉伸)
				if (weaponConfig->height > 0.0f && weaponConfig->width > 0.0f) {
					weaponNode->setSize(200.0f * weaponConfig->width / weaponConfig->height, 200.0f);
				}
				SpriteResource::apply(weaponSprite, weaponConfig->frameIdleRes, true); // 武器图非预载，异步加载
				weaponNode->setActive(true);
			} else {
				weaponNode->setActive(false); // 无武器配置时隐藏
			}
		}
		Boo::Node2D* arrowNode = dynamic_cast<Boo::Node2D*>(_m_ndRoleArea ? _m_ndRoleArea->getChildByName("Arrow") : nullptr);
		Boo::UISprite* arrowSprite = dynamic_cast<Boo::UISprite*>(arrowNode ? arrowNode->getComponent("UISprite") : nullptr);
		if (arrowSprite) {
			if (weaponConfig && weaponConfig->skill.isFrame == 0 && !weaponConfig->skill.frameRes.empty()) {
				SpriteResource::apply(arrowSprite, weaponConfig->skill.frameRes, true); // 技能箭图非预载，异步加载
				arrowNode->setActive(true);
			} else {
				arrowNode->setActive(false); // 无配套技能箭(或为序列帧)时隐藏
			}
		}
	}

	// 头像边框：按当前装备称号刷新(称号可能在弹窗打开期间被切换)
	refreshTitleBorder();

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

void PopupUserInfo::hide()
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

// 构建序列帧路径：目录/0.png ~ 目录/(count-1).png
void PopupUserInfo::_buildFrameList(const std::string& base, int count, std::vector<std::string>& out)
{
	out.clear();
	for (int i = 0; i < count; i++) {
		out.push_back(SpriteResource::frameName(SpriteResource::frame(base, i)));
	}
}

// 按当前装备称号刷新头像边框贴图(称号弹窗装备后/show时调用)
void PopupUserInfo::refreshTitleBorder()
{
	Boo::Node2D* borderNode = dynamic_cast<Boo::Node2D*>(_m_ndInfoArea ? _m_ndInfoArea->getChildByName("border") : nullptr);
	Boo::UISprite* borderSprite = dynamic_cast<Boo::UISprite*>(borderNode ? borderNode->getComponent("UISprite") : nullptr);
	if (borderSprite) {
		const TitleConfig* title = GlobalConfig::getTitleConfig(GlobalData::getTitleId());
		AvatarFrame::apply(borderSprite, title ? title->borderRes : "images/border/border-atlas.atlas#frame-100.png", true);
	}
}

// =========================================================================
// 遮罩创建(统一结构：720x1280默认图+黑色半透明+点击关闭+拦截)
// =========================================================================

void PopupUserInfo::_createMask()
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
// 面板创建(含bg/标题栏/关闭按钮/信息区/角色区/战力区)
// =========================================================================

void PopupUserInfo::_createPanel()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// panel是面板本体：尺寸=底板尺寸(缩放动画以面板中心对称)
	_m_ndPanel = new Boo::Node2D("panel");
	node->addChild(_m_ndPanel);
	_m_ndPanel->setPosition(-1.5f, -6.5f, 0.0f);
	_m_ndPanel->setSize(kPanelWidth, kPanelHeight);
	_m_ndPanel->setAnchor(0.5f, 0.5f);
	_m_ndPanel->setScale(0.5f, 0.5f, 0.5f); // 初始0.5，show时弹出

	// 点击面板区域不触发后面的事件
	_m_ndPanel->addComponent("UIInputEventIntercept");

	// bg：panel第一个子节点，底板(个人信息底板图，尺寸=图片像素)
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

	// RoleArea：半月背景图片400x320，显示宽度556，高度按图片比例计算。
	_m_ndRoleArea = new Boo::Node2D("RoleArea");
	_m_ndPanel->addChild(_m_ndRoleArea);
	_m_ndRoleArea->setPosition(10.5f, -7.525f, 0.0f);
	_m_ndRoleArea->setSize(556.0f, 556.0f * 320.0f / 400.0f);
	_m_ndRoleArea->setAnchor(0.5f, 0.5f);
	Boo::UISprite* roleSprite = dynamic_cast<Boo::UISprite*>(_m_ndRoleArea->addComponent("UISprite"));
	if (roleSprite) {
		// roleSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(roleSprite, "images/home/popup-role-stage.png", true);
	}

	// RoleAnim：角色序列帧动画节点(312.6x416.8的宽高各减少10%，中心下移20至y=26，show中play待机帧)
	Boo::Node2D* roleAnimNode = new Boo::Node2D("RoleAnim");
	_m_ndRoleArea->addChild(roleAnimNode);
	roleAnimNode->setPosition(-2.5f, 26.0f, 0.0f);
	roleAnimNode->setSize(281.34f, 375.12f);
	roleAnimNode->setAnchor(0.5f, 0.5f);
	Boo::UISprite* roleAnimSprite = dynamic_cast<Boo::UISprite*>(roleAnimNode->addComponent("UISprite"));
	if (roleAnimSprite) {
		// roleAnimSprite->setMaterial("shader/ui.mtl");
		roleAnimSprite->setSizeMode(Boo::ESizeMode::Custom);
	}
	roleAnimNode->addComponent("UIFrameAnimation");

	// =========================================================================
	// Weapon/Arrow：武器与配套技能箭(挂在RoleAnim之后渲染在其上层)
	// 模仿局内朝右下方攻击(瞄准方向(0.707,-0.707)，引擎+Y向上即屏幕右下)的摆位：
	// 局内玩家100宽，武器80x80置于半径40的圆上、按瞄准方向旋转-45°；技能箭60x10从武器中心射出。
	// 弹窗RoleAnim宽312.6，显示比例k=312.6/100=3.126，在此基础上整体再缩小0.2(即x0.8)：
	//   武器尺寸80*3.126*0.8≈200，中心偏移40*3.126*0.8=100(-45°方向分量各70.7)；
	//   箭尺寸60x10*3.126*0.8≈150x25，置于武器中心前方(局内半径50，箭头探出弓缘)。
	// show中按当前武器配置刷新贴图，贴图与尺寸缺省时隐藏。
	// =========================================================================
	Boo::Node2D* weaponNode = new Boo::Node2D("Weapon");
	_m_ndRoleArea->addChild(weaponNode);
	weaponNode->setPosition(-2.5f + 70.7f, 26.0f - 70.7f + 65.0f, 0.0f); // RoleAnim中心 + 45°方向偏移(70.7,-70.7) + 整体上移65
	weaponNode->setSize(200.0f, 200.0f); // 默认200x200,刷新时按武器配表宽高比例重定宽(高不变)
	weaponNode->setAnchor(0.5f, 0.5f);
	weaponNode->setEulerAngles(0.0f, 0.0f, -30.0f); // 朝右下方
	Boo::UISprite* weaponSprite = dynamic_cast<Boo::UISprite*>(weaponNode->addComponent("UISprite"));
	if (weaponSprite) {
		// weaponSprite->setMaterial("shader/ui.mtl");
		weaponSprite->setSizeMode(Boo::ESizeMode::Custom);
	}

	// Arrow：武器配套技能箭(弓与箭配套展示)，沿同方向置于武器前方
	Boo::Node2D* arrowNode = new Boo::Node2D("Arrow");
	_m_ndRoleArea->addChild(arrowNode);
	arrowNode->setPosition(-2.5f + 88.4f, 26.0f - 88.4f + 65.0f, 0.0f); // -45°方向偏移(88.4,-88.4) + 整体上移65
	arrowNode->setSize(150.0f, 25.0f);
	arrowNode->setAnchor(0.5f, 0.5f);
	arrowNode->setEulerAngles(0.0f, 0.0f, -30.0f); // 与武器同向
	Boo::UISprite* arrowSprite = dynamic_cast<Boo::UISprite*>(arrowNode->addComponent("UISprite"));
	if (arrowSprite) {
		// arrowSprite->setMaterial("shader/ui.mtl");
		arrowSprite->setSizeMode(Boo::ESizeMode::Custom);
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
	titleBarBg->setPosition(0.0f, 274.5f, 0.0f);
	titleBarBg->setSize(531.0f, 2.0f);
	titleBarBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite* titleBarSprite = dynamic_cast<Boo::UISprite*>(titleBarBg->addComponent("UISprite"));
	if (titleBarSprite) {
		// titleBarSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(titleBarSprite, "images/home/popup-title-line-0.png", true);
	}

	// Title：标题文字"个人信息"(fs83,#282820)
	_m_ndTitle = new Boo::Node2D("Title");
	_m_ndTitleBar->addChild(_m_ndTitle);
	_m_ndTitle->setPosition(0.5f, 305.5f, 0.0f);
	_m_ndTitle->setSize(240.0f, 100.0f);
	_m_ndTitle->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* titleText = dynamic_cast<Boo::UIBMFontText*>(_m_ndTitle->addComponent("UIBMFontText"));
	if (titleText) {
		// titleText->setMaterial("shader/ui.mtl");
		titleText->setBMFont("fonts/ink.fnt");
		titleText->setSize(76);
		titleText->setLineHeight(76);
		titleText->setColor(TextColors::Normal);
		titleText->setText("个人信息");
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

	// =========================================================================
	// InfoArea：个人信息区(容器节点，panel局部@(17,150))
	// 注：原底图popup-user-info-area.png是"区块下方装饰分隔线"(507x159仅底部2px深色横线)，
	// 半月背景上移后该线会横穿玩家序列帧上层，已移除
	// =========================================================================
	_m_ndInfoArea = new Boo::Node2D("InfoArea");
	_m_ndContent->addChild(_m_ndInfoArea);
	_m_ndInfoArea->setPosition(17.0f, 150.0f, 0.0f);
	_m_ndInfoArea->setSize(507.0f, 159.0f);
	_m_ndInfoArea->setAnchor(0.5f, 0.5f);

	// avatar：头像(85x85，同主界面顶部UerInfo，show中按角色设置贴图；点击打开称号弹窗)
	Boo::Node2D* avatarNode = new Boo::Node2D("avatar");
	_m_ndInfoArea->addChild(avatarNode);
	avatarNode->setPosition(-236.5f, 40.5f, 0.0f);
	avatarNode->setSize(85.0f, 85.0f);
	avatarNode->setAnchor(0.5f, 0.5f);
	Boo::UISprite* avatarSprite = dynamic_cast<Boo::UISprite*>(avatarNode->addComponent("UISprite"));
	if (avatarSprite) {
		// avatarSprite->setMaterial("shader/ui.mtl");
	}
	// 头像挂UIButton：点击触发回调(外部打开称号弹窗)
	avatarNode->addComponent("UIButton");
	Boo::UIButton* avatarBtn = dynamic_cast<Boo::UIButton*>(avatarNode->getComponent("UIButton"));
	avatarBtn->setType(Boo::EUIButtonType::Scale);
	if (avatarBtn) {
		avatarBtn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			Boo::audioManager->playSound("audios/button.mp3");
			if (_m_onTitleClick) {
				_m_onTitleClick();
			}
		});
	}

	// border：头像框(120x120，使用当前称号对应头像框)
	Boo::Node2D* borderNode = new Boo::Node2D("border");
	_m_ndInfoArea->addChild(borderNode);
	borderNode->setPosition(-236.5f, 40.0f, 0.0f);
	borderNode->setSize(120.0f, 120.0f);
	borderNode->setAnchor(0.5f, 0.5f);
	Boo::UISprite* borderSprite = dynamic_cast<Boo::UISprite*>(borderNode->addComponent("UISprite"));
	if (borderSprite) {
		// borderSprite->setMaterial("shader/ui.mtl");
		const TitleConfig* title = GlobalConfig::getTitleConfig(GlobalData::getTitleId());
        AvatarFrame::apply(borderSprite, title ? title->borderRes : "images/border/border-atlas.atlas#frame-100.png", true);
	}

	// 等级行：标签"等级"(fs41纯黑，左对齐紧挨头像框右侧) + 数值"Lv.X"(fs41，紧挨标签实测宽度+6)
	// 整体右移20，等级行下移5
	Boo::Node2D* levelLabelNode = new Boo::Node2D("LevelLabel");
	_m_ndInfoArea->addChild(levelLabelNode);
	levelLabelNode->setPosition(-151.5f, 69.5f, 0.0f);
	levelLabelNode->setAnchor(0.0f, 0.5f);
	Boo::UIBMFontText* levelLabelText = dynamic_cast<Boo::UIBMFontText*>(levelLabelNode->addComponent("UIBMFontText"));
	if (levelLabelText) {
		// levelLabelText->setMaterial("shader/ui.mtl");
		levelLabelText->setBMFont("fonts/ink.fnt");
		levelLabelText->setSize(41);
		levelLabelText->setLineHeight(41);
		levelLabelText->setColor(TextColors::Normal);
		levelLabelText->setText("等级");
	}

	// 实测标签宽度(fs41两字约57px)，数值紧挨标签右侧显示
	float levelLabelOffset = 63.0f; // 兜底：两字标签宽57+6间隙
	if (levelLabelText && levelLabelText->getBMFont()) {
		float labelWidth = 0.0f;
		float labelHeight = 0.0f;
		Boo::BMFontManager::getInstance()->getTextSize(
			Boo::FmtUtil::utf8_to_wstring("等级"), 41, 41, levelLabelText->getBMFont(), labelWidth, labelHeight);
		if (labelWidth > 0.0f) {
			levelLabelOffset = labelWidth + 6.0f;
		}
	}

	Boo::Node2D* levelValueNode = new Boo::Node2D("LevelValue");
	_m_ndInfoArea->addChild(levelValueNode);
	levelValueNode->setPosition(-151.5f + levelLabelOffset, 69.5f, 0.0f);
	levelValueNode->setAnchor(0.0f, 0.5f);
	Boo::UIBMFontText* levelValueText = dynamic_cast<Boo::UIBMFontText*>(levelValueNode->addComponent("UIBMFontText"));
	if (levelValueText) {
		// levelValueText->setMaterial("shader/ui.mtl");
		levelValueText->setBMFont("fonts/ink.fnt");
		levelValueText->setSize(41);
		levelValueText->setLineHeight(41);
		levelValueText->setColor(TextColors::Positive);
	}

	// 金币行：标签"金币"(fs41纯黑) + 数值(fs41，紧挨标签实测宽度+6)，整体右移20
	Boo::Node2D* goldLabelNode = new Boo::Node2D("GoldLabel");
	_m_ndInfoArea->addChild(goldLabelNode);
	goldLabelNode->setPosition(-151.5f, 22.5f, 0.0f);
	goldLabelNode->setAnchor(0.0f, 0.5f);
	Boo::UIBMFontText* goldLabelText = dynamic_cast<Boo::UIBMFontText*>(goldLabelNode->addComponent("UIBMFontText"));
	if (goldLabelText) {
		// goldLabelText->setMaterial("shader/ui.mtl");
		goldLabelText->setBMFont("fonts/ink.fnt");
		goldLabelText->setSize(41);
		goldLabelText->setLineHeight(41);
		goldLabelText->setColor(TextColors::Normal);
		goldLabelText->setText("金币");
	}

	// 实测标签宽度(fs41两字约57px)，数值紧挨标签右侧显示
	float goldLabelOffset = 63.0f; // 兜底：两字标签宽57+6间隙
	if (goldLabelText && goldLabelText->getBMFont()) {
		float labelWidth = 0.0f;
		float labelHeight = 0.0f;
		Boo::BMFontManager::getInstance()->getTextSize(
			Boo::FmtUtil::utf8_to_wstring("金币"), 41, 41, goldLabelText->getBMFont(), labelWidth, labelHeight);
		if (labelWidth > 0.0f) {
			goldLabelOffset = labelWidth + 6.0f;
		}
	}

	Boo::Node2D* goldValueNode = new Boo::Node2D("GoldValue");
	_m_ndInfoArea->addChild(goldValueNode);
	goldValueNode->setPosition(-151.5f + goldLabelOffset, 22.5f, 0.0f);
	goldValueNode->setAnchor(0.0f, 0.5f);
	Boo::UIBMFontText* goldValueText = dynamic_cast<Boo::UIBMFontText*>(goldValueNode->addComponent("UIBMFontText"));
	if (goldValueText) {
		// goldValueText->setMaterial("shader/ui.mtl");
		goldValueText->setBMFont("fonts/ink.fnt");
		goldValueText->setSize(41);
		goldValueText->setLineHeight(41);
		goldValueText->setColor(TextColors::Positive);
	}

	// =========================================================================
	// PowerArea：属性行1(上条,popup-user-power-area.png 522x51.75,panel局部@(0,-247.25),与下条间隔5)
	// 战力值:数值 生命值:数值(标签纯黑fs48+数值深红fs48，show中刷新数值)
	// =========================================================================
	_m_ndPowerArea = new Boo::Node2D("PowerArea");
	_m_ndContent->addChild(_m_ndPowerArea);
	_m_ndPowerArea->setPosition(0.0f, -237.25f, 0.0f);
	_m_ndPowerArea->setSize(522.0f, 51.75f);
	_m_ndPowerArea->setAnchor(0.5f, 0.5f);
	Boo::UISprite* powerSprite = dynamic_cast<Boo::UISprite*>(_m_ndPowerArea->addComponent("UISprite"));
	if (powerSprite) {
		// powerSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(powerSprite, "images/home/home-atlas.atlas#popup-user-power-area.png", true);
	}

	// 三列布局(行宽522，每列约174)：战力/生命/移速，fs36标签+数值(文字整体右移30，底板不动)
	createStatText(_m_ndPowerArea, "Power", -215.0f, "战力:");
	createStatText(_m_ndPowerArea, "Hp", -55.0f, "生命:");
	createStatText(_m_ndPowerArea, "Move", 105.0f, "移速:");

	// =========================================================================
	// AttrArea：属性行2(下条,同底图522x51.75,panel局部@(0,-304))
	// 射速:数值 闪避率:数值 暴击率:数值
	// =========================================================================
	_m_ndAttrArea = new Boo::Node2D("AttrArea");
	_m_ndContent->addChild(_m_ndAttrArea);
	_m_ndAttrArea->setPosition(0.0f, -294.0f, 0.0f);
	_m_ndAttrArea->setSize(522.0f, 51.75f);
	_m_ndAttrArea->setAnchor(0.5f, 0.5f);
	Boo::UISprite* attrSprite = dynamic_cast<Boo::UISprite*>(_m_ndAttrArea->addComponent("UISprite"));
	if (attrSprite) {
		// attrSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(attrSprite, "images/home/home-atlas.atlas#popup-user-power-area.png", true);
	}

	// 三列布局：射速/闪避率/暴击率，fs36标签+数值(闪避暴击为概率百分比，show中刷新，文字整体右移30)
	createStatText(_m_ndAttrArea, "AtkSpeed", -215.0f, "射速:");
	createStatText(_m_ndAttrArea, "Dodge", -55.0f, "闪避率:");
	createStatText(_m_ndAttrArea, "Crit", 105.0f, "暴击率:");
}

// =========================================================================
// panel动画：show 当前->1.0，hide 当前->0.5(结束后隐藏节点)
// =========================================================================

void PopupUserInfo::_updatePanelAnim(float deltaTime)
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
