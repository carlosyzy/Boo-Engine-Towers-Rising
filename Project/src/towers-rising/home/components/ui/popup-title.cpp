#include "../../../core/avatar-frame.h"
#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "popup-title.h"
#include "popup-title-item.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/font/bmfont-manager.h"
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

// 列表：唯一item内三列排布元素(152x180,同签到普通格)，列间距175(列x=-175/0/175)，行间距18.5
static const int kRowColumns = 3;
static const float kElementWidth = 152.0f;
static const float kElementHeight = 180.0f;
static const float kElementColSpacing = 175.0f;
static const float kElementRowSpacing = 18.5f;

PopupTitle::PopupTitle(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_ndMask(nullptr)
	, _m_ndPanel(nullptr)
	, _m_ndBg(nullptr)
	, _m_ndContent(nullptr)
	, _m_ndTitleBar(nullptr)
	, _m_ndTitle(nullptr)
	, _m_ndClose(nullptr)
	, _m_ndTitleBorder(nullptr)
	, _m_ndTitleName(nullptr)
	, _m_ndLockTag(nullptr)
	, _m_ndBtnUse(nullptr)
	, _m_previewTitleId(-1)
	, _m_ndListView(nullptr)
	, _m_ndItemRow(nullptr)
	, _m_listView(nullptr)
	, _m_onTitleEquipped(nullptr)
	, _m_onToast(nullptr)
	, _m_isAnimating(false)
	, _m_isHiding(false)
	, _m_animTime(0.0f)
	, _m_animDuration(0.15f)
	, _m_animFromScale(0.5f)
	, _m_animToScale(1.0f)
{
}

PopupTitle::~PopupTitle() {}

void PopupTitle::OnAwake()
{
	_createMask();
	_createPanel();
	// 不播动画，首次show时弹出
}

void PopupTitle::OnEnable() {}

void PopupTitle::Update(float deltaTime)
{
	_updatePanelAnim(deltaTime);
}

void PopupTitle::LateUpdate(float deltaTime) {}

void PopupTitle::OnDisable() {}

void PopupTitle::OnDestroy()
{
}

void PopupTitle::show()
{
	// 预览默认为当前装备称号
	_m_previewTitleId = GlobalData::getTitleId();

	// 刷新预览区
	_refreshCurrent();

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

void PopupTitle::hide()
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

void PopupTitle::_createMask()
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
// 面板创建(含bg/标题栏/关闭按钮/当前称号展示/列表视口)
// =========================================================================

void PopupTitle::_createPanel()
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

	// Title：标题文字"称号"(fs75,纯黑)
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
		titleText->setText("称号");
	}

	// Content：panel第三个子节点，内容区容器(@(0,0)与panel同尺寸，子节点直接用panel局部坐标)
	_m_ndContent = new Boo::Node2D("Content");
	_m_ndPanel->addChild(_m_ndContent);
	_m_ndContent->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndContent->setSize(kPanelWidth, kPanelHeight);
	_m_ndContent->setAnchor(0.5f, 0.5f);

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
	// 当前使用称号展示：角色头像(85x85,同个人信息) + 头像框(120x120,同个人信息) + 称号名(下方fs40)
	// =========================================================================
	// Avatar：当前装备角色头像(先添加渲染在头像框下层，show中按角色刷新贴图)
	Boo::Node2D* avatarNode = new Boo::Node2D("Avatar");
	_m_ndContent->addChild(avatarNode);
	avatarNode->setPosition(0.0f, 185.0f, 0.0f);
	avatarNode->setSize(85.0f, 85.0f);
	avatarNode->setAnchor(0.5f, 0.5f);
	Boo::UISprite* avatarSprite = dynamic_cast<Boo::UISprite*>(avatarNode->addComponent("UISprite"));
	if (avatarSprite) {
		// avatarSprite->setMaterial("shader/ui.mtl");
	}

	_m_ndTitleBorder = new Boo::Node2D("TitleBorder");
	_m_ndContent->addChild(_m_ndTitleBorder);
	_m_ndTitleBorder->setPosition(0.0f, 185.0f, 0.0f);
	_m_ndTitleBorder->setSize(120.0f, 120.0f);
	_m_ndTitleBorder->setAnchor(0.5f, 0.5f);
	Boo::UISprite* borderSprite = dynamic_cast<Boo::UISprite*>(_m_ndTitleBorder->addComponent("UISprite"));
	if (borderSprite) {
		// borderSprite->setMaterial("shader/ui.mtl");
		borderSprite->setSizeMode(Boo::ESizeMode::Custom);
	}

	// TitleName：当前称号名(预览正下方,fs40纯黑)
	_m_ndTitleName = new Boo::Node2D("TitleName");
	_m_ndContent->addChild(_m_ndTitleName);
	_m_ndTitleName->setPosition(0.0f, 88.0f, 0.0f);
	_m_ndTitleName->setSize(400.0f, 55.0f);
	_m_ndTitleName->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* nameText = dynamic_cast<Boo::UIBMFontText*>(_m_ndTitleName->addComponent("UIBMFontText"));
	if (nameText) {
		// nameText->setMaterial("shader/ui.mtl");
		nameText->setBMFont("fonts/ink.fnt");
		nameText->setSize(40);
		nameText->setLineHeight(40);
		nameText->setColor(TextColors::Normal);
		nameText->setText("");
	}

	// =========================================================================
	// LockTag：未解锁标记(锁图标+未解锁文本,预览区右侧上边界,预览未解锁时显示)
	// =========================================================================
	_m_ndLockTag = new Boo::Node2D("LockTag");
	_m_ndContent->addChild(_m_ndLockTag);
	_m_ndLockTag->setPosition(235.0f, 215.0f, 0.0f); // 头像框(中心y=185)头部高度右侧
	_m_ndLockTag->setSize(120.0f, 130.0f);
	_m_ndLockTag->setAnchor(0.5f, 0.5f);

	// Lock：锁图标(52x52,同角色弹窗lock-closed)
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

	// =========================================================================
	// BtnUse：使用按钮(98.4x52.5,底图同角色弹窗使用按钮,预览区右侧下边界,
	// 预览已解锁且非使用中时显示,点击装备预览称号)
	// =========================================================================
	_m_ndBtnUse = new Boo::Node2D("BtnUse");
	_m_ndContent->addChild(_m_ndBtnUse);
	_m_ndBtnUse->setPosition(212.8f, 110.0f, 0.0f); // 预览区下边界(称号名右侧)高度
	_m_ndBtnUse->setSize(98.4f, 52.5f);
	_m_ndBtnUse->setAnchor(0.5f, 0.5f);
	Boo::UISprite* useSprite = dynamic_cast<Boo::UISprite*>(_m_ndBtnUse->addComponent("UISprite"));
	if (useSprite) {
		// useSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(useSprite, "images/home/home-atlas.atlas#popup-btn-claim.png", true);
	}

	// 按钮文字(同角色弹窗使用按钮样式：fs38,#fff8eaff)
	Boo::Node2D* useTextNode = new Boo::Node2D("Text");
	_m_ndBtnUse->addChild(useTextNode);
	useTextNode->setPosition(0.0f, 1.0f, 0.0f);
	useTextNode->setSize(135.0f, 60.0f);
	useTextNode->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* useText = dynamic_cast<Boo::UIBMFontText*>(useTextNode->addComponent("UIBMFontText"));
	if (useText) {
		// useText->setMaterial("shader/ui.mtl");
		useText->setBMFont("fonts/ink.fnt");
		useText->setSize(38);
		useText->setLineHeight(38);
		useText->setColor(TextColors::White);
		useText->setText("使用");
	}
	_m_ndBtnUse->addComponent("UIButton");
	Boo::UIButton* useBtn = dynamic_cast<Boo::UIButton*>(_m_ndBtnUse->getComponent("UIButton"));
	useBtn->setType(Boo::EUIButtonType::Scale);
	if (useBtn) {
		useBtn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			_equipTitle(_m_previewTitleId);
		});
	}
	_m_ndBtnUse->setActive(false);

	// 列表视口
	_createListView();
}

// 创建列表视口：节点+UIListView(垂直滚动,item工厂创建一排2个元素的行)
void PopupTitle::_createListView()
{
	if (!_m_ndContent) return;

	// ListBg：列表背景(listview节点下层，先于ListView创建保证渲染在其下)，
	// 使用item同款底图，染淡沙色与item的淡米色区分但不突兀
	Boo::Node2D* listBg = new Boo::Node2D("ListBg");
	_m_ndContent->addChild(listBg);
	listBg->setPosition(0.0f, -135.0f, 0.0f);
	listBg->setSize(550.0f, 380.0f);
	listBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite* bgSprite = dynamic_cast<Boo::UISprite*>(listBg->addComponent("UISprite"));
	if (bgSprite) {
		// bgSprite->setMaterial("shader/ui.mtl");
		bgSprite->setSizeMode(Boo::ESizeMode::Custom);
        SpriteResource::apply(bgSprite, "images/home/weapon-list-bg.png", true);
		bgSprite->setColor(1.0f, 1.0f, 1.0f, 1.0f);
	}

	// ListView：列表视口(560x350,位于当前称号名下方)
	_m_ndListView = new Boo::Node2D("ListView");
	_m_ndContent->addChild(_m_ndListView);
	_m_ndListView->setPosition(0.0f, -135.0f, 0.0f);
	_m_ndListView->setSize(560.0f, 350.0f);
	_m_ndListView->setAnchor(0.5f, 0.5f);

	_m_listView = dynamic_cast<Boo::UIListView*>(_m_ndListView->addComponent("UIListView"));
	if (_m_listView) {
		// item创建工厂：唯一item节点(元素容器,元素在_rebuildElements中添加)
		_m_listView->onCreateItemCallback([this]() { return _createItemNode(); });
		// 展示列表在show时重建，这里先按0初始化
		_m_listView->initListView(1, 0);
	}
}

// 列表item工厂：创建唯一item节点(元素容器)，创建后立即填充全部元素
Boo::Node2D* PopupTitle::_createItemNode()
{
	// 唯一item节点(宽高在_rebuildElements中按实际数量重置)
	_m_ndItemRow = new Boo::Node2D("ItemRow");
	_m_ndItemRow->setSize(502.0f, kElementHeight);
	_m_ndItemRow->setAnchor(0.5f, 0.5f);

	// 按实际数量创建全部元素(两列排布)并重置item宽高
	_rebuildElements();

	return _m_ndItemRow;
}

// 在唯一item内按实际数量创建元素节点(一个节点+PopupTitleItem组件+UIButton，
// 两列排布，x=-150/+150，y自item顶部往下)，并重置item宽高(宽600,高=行数*元素高+行间距)
void PopupTitle::_rebuildElements()
{
	if (!_m_ndItemRow) return;

	const std::vector<int>& titleIds = GlobalConfig::getAllTitleIds();
	const int count = (int)titleIds.size();

	// 元素节点按需创建(只创建一次，后续复用)
	for (int i = (int)_m_items.size(); i < count; i++) {
		Boo::Node2D* elemNode = new Boo::Node2D("Element" + std::to_string(i));
		_m_ndItemRow->addChild(elemNode);
		elemNode->setSize(kElementWidth, kElementHeight);
		elemNode->setAnchor(0.5f, 0.5f);

		// 绑定自定义元素组件(详细显示与点击监听在PopupTitleItem内实现)
		PopupTitleItem* item = dynamic_cast<PopupTitleItem*>(elemNode->addComponent("PopupTitleItem"));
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

// 刷新全部元素数据(预览/锁定/使用中状态)
void PopupTitle::_refreshItems()
{
	const std::vector<int>& titleIds = GlobalConfig::getAllTitleIds();

	for (size_t i = 0; i < _m_items.size(); i++) {
		if (i < titleIds.size()) {
			// 每次show/刷新都重新初始化：数据与点击回调
			_m_items[i]->setData(titleIds[i]);
			_m_items[i]->setClickCallback([this](int titleId) { _previewTitle(titleId); }); // item内部监听点击,回调切换预览
			_m_items[i]->setSelected(titleIds[i] == _m_previewTitleId);               // 预览中=选中绿底
			_m_items[i]->setLocked(!GlobalData::isTitleUnlocked(titleIds[i]));        // 未解锁=锁图标+暗底
			_m_items[i]->setInUse(titleIds[i] == GlobalData::getTitleId());           // 装备中=使用中文本
		}
	}
}

// 按预览称号刷新预览区：头像框贴图+称号名+未解锁标记/使用按钮
void PopupTitle::_refreshCurrent()
{
	const TitleConfig* config = GlobalConfig::getTitleConfig(_m_previewTitleId);

	// 角色头像：按当前绑定角色读Player表icon(同个人信息界面)，未配置时默认图
	Boo::Node2D* avatarNode = dynamic_cast<Boo::Node2D*>(_m_ndContent ? _m_ndContent->getChildByName("Avatar") : nullptr);
	Boo::UISprite* avatarSprite = dynamic_cast<Boo::UISprite*>(avatarNode ? avatarNode->getComponent("UISprite") : nullptr);
	if (avatarSprite) {
		const CombatPlayerConfig* roleConfig = GlobalConfig::getCombatPlayerConfig(GlobalData::playerRoleId);
		if (roleConfig && !roleConfig->icon.empty()) {
			SpriteResource::apply(avatarSprite, roleConfig->icon, true); // 头像图标非预载，异步加载
		} else {
			SpriteResource::apply(avatarSprite, Boo::AssetBuiltinTexture::Default);
		}
	}

	// 头像框
	Boo::UISprite* borderSprite = dynamic_cast<Boo::UISprite*>(_m_ndTitleBorder ? _m_ndTitleBorder->getComponent("UISprite") : nullptr);
	if (borderSprite) {
		if (config && !config->borderRes.empty()) {
			AvatarFrame::apply(borderSprite, config->borderRes, true); // 边框图非预载，异步加载
			_m_ndTitleBorder->setActive(true);
		} else {
			_m_ndTitleBorder->setActive(false);
		}
	}

	// 称号名
	Boo::UIBMFontText* nameText = dynamic_cast<Boo::UIBMFontText*>(_m_ndTitleName ? _m_ndTitleName->getComponent("UIBMFontText") : nullptr);
	if (nameText) {
		nameText->setText(config ? config->name : "");
	}

	// 未解锁标记：预览称号未解锁时显示(右侧上边界)
	const bool unlocked = GlobalData::isTitleUnlocked(_m_previewTitleId);
	if (_m_ndLockTag) {
		_m_ndLockTag->setActive(!unlocked);
	}

	// 使用按钮：预览称号已解锁且非使用中时显示(右侧下边界)
	const bool inUse = (_m_previewTitleId == GlobalData::getTitleId());
	if (_m_ndBtnUse) {
		_m_ndBtnUse->setActive(unlocked && !inUse);
	}
}

// 切换预览称号(点击item,解锁与否都可预览)：更新预览区与列表选中态
void PopupTitle::_previewTitle(int titleId)
{
	if (titleId < 0) return;
	Boo::audioManager->playSound("audios/button.mp3");
	if (titleId == _m_previewTitleId) return;
	_m_previewTitleId = titleId;
	_refreshCurrent();
	_refreshItems();
}

// 装备称号：已解锁写回并刷新(触发回调)，未解锁提示
void PopupTitle::_equipTitle(int titleId)
{
	// 未解锁：提示并返回
	if (!GlobalData::isTitleUnlocked(titleId)) {
		Boo::audioManager->playSound("audios/button.mp3");
		LOGI("[TowersRising:PopupTitle]::title %d not unlocked", titleId);
		if (_m_onToast) {
			_m_onToast("称号未解锁");
		}
		return;
	}

	Boo::audioManager->playSound("audios/button.mp3");

	// 装备称号(写回本地缓存 titleId)
	if (GlobalData::equipTitle(titleId)) {
		LOGI("[TowersRising:PopupTitle]::equip title %d", GlobalData::getTitleId());
	}

	// 刷新当前称号与列表元素
	_refreshCurrent();
	_refreshItems();

	if (_m_onTitleEquipped) {
		_m_onTitleEquipped(GlobalData::getTitleId());
	}
}

// =========================================================================
// panel动画：show 当前->1.0，hide 当前->0.5(结束后隐藏节点)
// =========================================================================

void PopupTitle::_updatePanelAnim(float deltaTime)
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
