#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "popup-title-item.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "../../../global/global-config.h"

// 底色：未选中=白(不染色)、选中(预览中)=绿(同签到item今日焦点)、未解锁=偏暗
static const float kColorWhite[4]     = {1.0f, 1.0f, 1.0f, 1.0f};
static const float kColorSelected[4] = {0.16f, 0.55f, 0.28f, 1.0f};
static const float kColorLocked[4]   = {0.62f, 0.62f, 0.62f, 1.0f};

// 按下后位移超过该阈值(像素)视为拖动，松开不触发点击
static const float kClickDragThreshold = 7.0f;

PopupTitleItem::PopupTitleItem(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_titleId(-1)
	, _m_selected(false)
	, _m_locked(false)
	, _m_inUse(false)
	, _m_onClick(nullptr)
	, _m_isPressed(false)
	, _m_isDragMoved(false)
	, _m_touchX(0.0f)
	, _m_touchY(0.0f)
	, _m_touchOffset(0.0f)
	, _m_touchStartId(0)
	, _m_touchMoveId(0)
	, _m_touchEndId(0)
	, _m_sprite(nullptr)
	, _m_iconSprite(nullptr)
	, _m_nameText(nullptr)
	, _m_lockNode(nullptr)
	, _m_stateText(nullptr)
{
}

PopupTitleItem::~PopupTitleItem() {}

void PopupTitleItem::OnAwake()
{
	_createNodes();
}

void PopupTitleItem::OnEnable()
{
	// 注册节点触摸事件(start/move/end)，实现组件内点击监听
	_registerTouchEvents();
}

void PopupTitleItem::Update(float deltaTime) {}

void PopupTitleItem::LateUpdate(float deltaTime) {}

void PopupTitleItem::OnDisable()
{
	_unregisterTouchEvents();
}

// 注册节点触摸事件：start记录起点/move判定拖动/end判定点击并触发回调
void PopupTitleItem::_registerTouchEvents()
{
	Boo::Node2D* node2d = dynamic_cast<Boo::Node2D*>(_node);
	if (!node2d || _m_touchStartId != 0)
		return;

	_m_touchStartId = Boo::input->onNodeTouchStart(node2d, [this](Boo::FNodeTouchEvent& event)
		{ this->_onTouchStart(event); }, this);
	_m_touchMoveId = Boo::input->onNodeTouchMove(node2d, [this](Boo::FNodeTouchEvent& event)
		{ this->_onTouchMove(event); }, this);
	_m_touchEndId = Boo::input->onNodeTouchEnd(node2d, [this](Boo::FNodeTouchEvent& event)
		{ this->_onTouchEnd(event); }, this);
}

// 注销节点触摸事件
void PopupTitleItem::_unregisterTouchEvents()
{
	Boo::Node2D* node2d = dynamic_cast<Boo::Node2D*>(_node);
	if (!node2d)
		return;

	if (_m_touchStartId != 0) {
		Boo::input->offNodeTouch(node2d, _m_touchStartId);
		_m_touchStartId = 0;
	}
	if (_m_touchMoveId != 0) {
		Boo::input->offNodeTouch(node2d, _m_touchMoveId);
		_m_touchMoveId = 0;
	}
	if (_m_touchEndId != 0) {
		Boo::input->offNodeTouch(node2d, _m_touchEndId);
		_m_touchEndId = 0;
	}
}

// 按下：记录起点，视为一次潜在点击
void PopupTitleItem::_onTouchStart(Boo::FNodeTouchEvent& event)
{
	_m_isPressed = true;
	_m_isDragMoved = false;
	_m_touchX = event.worldX;
	_m_touchY = event.worldY;
	_m_touchOffset = 0.0f;
}

// 移动：位移超过阈值视为拖动，松开不再当作点击
void PopupTitleItem::_onTouchMove(Boo::FNodeTouchEvent& event)
{
	if (!_m_isPressed)
		return;

	const float dx = event.worldX - _m_touchX;
	const float dy = event.worldY - _m_touchY;
	_m_touchOffset += dx * dx + dy * dy;
	_m_touchOffset = sqrt(_m_touchOffset);
	if (_m_touchOffset > kClickDragThreshold) {
		_m_isDragMoved = true;
	}
}

// 松开：按下且未拖出阈值则为点击，触发回调返回当前称号id
void PopupTitleItem::_onTouchEnd(Boo::FNodeTouchEvent& event)
{
	if (!_m_isPressed)
		return;

	_m_isPressed = false;
	if (!_m_isDragMoved && _m_onClick && _m_titleId >= 0) {
		_m_onClick(_m_titleId);
	}
}

void PopupTitleItem::OnDestroy()
{
}

// 创建节点内容：item底图 + 称号图标 + 称号名文本
void PopupTitleItem::_createNodes()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	const float nodeWidth = node->getSize().getWidth();
	const float nodeHeight = node->getSize().getHeight();

	// item底图(签到item同款行底图，尺寸=节点尺寸)
	_m_sprite = dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"));
	if (_m_sprite) {
		// _m_sprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(_m_sprite, "images/home/home-atlas.atlas#popup-signin-item-r1.png", true); // 行底图非预载，异步加载
		_m_sprite->setColor(kColorWhite[0], kColorWhite[1], kColorWhite[2], kColorWhite[3]);
	}

	// Icon：称号图标(宽=节点宽80%正方形，x=0居中，y上移15避开底部名称)，setData中按Title表刷新
	Boo::Node2D* iconNode = new Boo::Node2D("Icon");
	node->addChild(iconNode);
	const float iconSize = nodeWidth * 0.8f;
	iconNode->setPosition(0.0f, 15.0f, 0.0f);
	iconNode->setSize(iconSize, iconSize);
	iconNode->setAnchor(0.5f, 0.5f);
	_m_iconSprite = dynamic_cast<Boo::UISprite*>(iconNode->addComponent("UISprite"));
	if (_m_iconSprite) {
		// _m_iconSprite->setMaterial("shader/ui.mtl");
	}

	// Name：称号名文本(靠下边界，fs30纯黑)，setData中刷新
	Boo::Node2D* nameNode = new Boo::Node2D("Name");
	node->addChild(nameNode);
	nameNode->setPosition(0.0f, -nodeHeight / 2.0f + 25.0f, 0.0f);
	nameNode->setSize(nodeWidth, 35.0f);
	nameNode->setAnchor(0.5f, 0.5f);
	_m_nameText = dynamic_cast<Boo::UIBMFontText*>(nameNode->addComponent("UIBMFontText"));
	if (_m_nameText) {
		// _m_nameText->setMaterial("shader/ui.mtl");
		_m_nameText->setBMFont("fonts/ink.fnt");
		_m_nameText->setSize(30);
		_m_nameText->setLineHeight(30);
		_m_nameText->setColor(TextColors::Normal);
		_m_nameText->setText("");
	}

	// Lock：锁图标(36x36,右上角,未解锁时显示，同角色弹窗lock-closed)
	_m_lockNode = new Boo::Node2D("Lock");
	node->addChild(_m_lockNode);
	_m_lockNode->setPosition(nodeWidth / 2.0f - 21.0f, nodeHeight / 2.0f - 21.0f, 0.0f);
	_m_lockNode->setSize(36.0f, 36.0f);
	_m_lockNode->setAnchor(0.5f, 0.5f);
	Boo::UISprite* lockSprite = dynamic_cast<Boo::UISprite*>(_m_lockNode->addComponent("UISprite"));
	if (lockSprite) {
		// lockSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(lockSprite, "images/home/home-atlas.atlas#lock-closed.png", true);
	}
	_m_lockNode->setActive(false);

	// State：使用中文本(右上角锁位置,装备中显示,fs26深红)
	Boo::Node2D* stateNode = new Boo::Node2D("State");
	node->addChild(stateNode);
	stateNode->setPosition(nodeWidth / 2.0f - 38.0f, nodeHeight / 2.0f - 21.0f, 0.0f);
	stateNode->setSize(76.0f, 32.0f);
	stateNode->setAnchor(0.5f, 0.5f);
	_m_stateText = dynamic_cast<Boo::UIBMFontText*>(stateNode->addComponent("UIBMFontText"));
	if (_m_stateText) {
		// _m_stateText->setMaterial("shader/ui.mtl");
		_m_stateText->setBMFont("fonts/ink.fnt");
		_m_stateText->setSize(26);
		_m_stateText->setLineHeight(26);
		_m_stateText->setColor(TextColors::Positive);
		_m_stateText->setText("使用中");
	}
	stateNode->setActive(false);
}

void PopupTitleItem::setData(int titleId)
{
	_m_titleId = titleId;

	const TitleConfig* config = GlobalConfig::getTitleConfig(titleId);

	// 称号图标(Title表borderRes)
	if (_m_iconSprite) {
		if (config && !config->borderRes.empty()) {
			SpriteResource::apply(_m_iconSprite, config->borderRes, true); // 称号图非预载，异步加载
		} else {
			SpriteResource::apply(_m_iconSprite, Boo::AssetBuiltinTexture::Default);
		}
	}

	// 称号名
	if (_m_nameText) {
		_m_nameText->setText(config ? config->name : "");
	}
}

void PopupTitleItem::setSelected(bool selected)
{
	_m_selected = selected;
	_refreshDisplay();
}

void PopupTitleItem::setLocked(bool locked)
{
	_m_locked = locked;
	_refreshDisplay();
}

void PopupTitleItem::setInUse(bool inUse)
{
	_m_inUse = inUse;
	_refreshDisplay();
}

void PopupTitleItem::setClickCallback(std::function<void(int)> callback)
{
	_m_onClick = callback;
}

// 按状态刷新：底图颜色(选中绿/未解锁暗/默认白) + 右上角显示(使用中文本/锁图标)
void PopupTitleItem::_refreshDisplay()
{
	if (_m_sprite) {
		const float* color = kColorWhite;
		if (_m_selected) {
			color = kColorSelected;
		} else if (_m_locked) {
			color = kColorLocked;
		}
		_m_sprite->setColor(color[0], color[1], color[2], color[3]);
	}

	// 右上角：使用中文本 > 锁图标
	if (_m_lockNode) {
		_m_lockNode->setActive(_m_locked && !_m_inUse);
	}
	Boo::Node2D* stateNode = dynamic_cast<Boo::Node2D*>(_m_stateText ? _m_stateText->getNode() : nullptr);
	if (stateNode) {
		stateNode->setActive(_m_inUse);
	}
}
