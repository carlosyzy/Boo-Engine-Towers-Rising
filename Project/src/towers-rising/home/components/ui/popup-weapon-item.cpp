#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "../../../global/global-config.h"
#include "popup-weapon-item.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include <cmath>

// 底色：未选中=白(不染色)、选中(预览中)=绿(同签到item今日焦点)、未解锁=偏暗
static const float kColorWhite[4]     = {1.0f, 1.0f, 1.0f, 1.0f};
static const float kColorLocked[4]   = {0.62f, 0.62f, 0.62f, 1.0f};

// 按下后移动距离超过该阈值(像素)视为拖动，松开不触发点击
static const float kClickDragThreshold = 5.0f;

PopupWeaponItem::PopupWeaponItem(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_weaponId(-1)
	, _m_selected(false)
	, _m_locked(false)
	, _m_inUse(false)
	, _m_onClick(nullptr)
	, _m_isPressed(false)
	, _m_isDragMoved(false)
	, _m_touchX(0.0f)
	, _m_touchY(0.0f)
	, _m_touchStartId(0)
	, _m_touchMoveId(0)
	, _m_touchEndId(0)
	, _m_touchOffset(0.0f)
	, _m_sprite(nullptr)
	, _m_bowNode(nullptr)
	, _m_bowSprite(nullptr)
	, _m_arrowNode(nullptr)
	, _m_arrowSprite(nullptr)
	, _m_nameText(nullptr)
	, _m_lockNode(nullptr)
	, _m_stateText(nullptr)
{
}

PopupWeaponItem::~PopupWeaponItem() {}

void PopupWeaponItem::OnAwake()
{
	_createNodes();
}

void PopupWeaponItem::OnEnable()
{
	// 注册节点触摸事件(start/move/end)，实现组件内点击监听
	_registerTouchEvents();
}

void PopupWeaponItem::Update(float deltaTime) {}

void PopupWeaponItem::LateUpdate(float deltaTime) {}

void PopupWeaponItem::OnDisable()
{
	_unregisterTouchEvents();
}

void PopupWeaponItem::OnDestroy()
{
}

// 注册节点触摸事件：start记录起点/move判定拖动/end判定点击并触发回调
void PopupWeaponItem::_registerTouchEvents()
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
void PopupWeaponItem::_unregisterTouchEvents()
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
void PopupWeaponItem::_onTouchStart(Boo::FNodeTouchEvent& event)
{
	_m_isPressed = true;
	_m_isDragMoved = false;
	_m_touchX = event.worldX;
	_m_touchY = event.worldY;
	_m_touchOffset = 0.0f;
}

// 移动：位移超过阈值视为拖动，松开不再当作点击
void PopupWeaponItem::_onTouchMove(Boo::FNodeTouchEvent& event)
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

// 松开：按下且未拖出阈值则为点击，触发回调返回当前武器id
void PopupWeaponItem::_onTouchEnd(Boo::FNodeTouchEvent& event)
{
	if (!_m_isPressed)
		return;

	_m_isPressed = false;
	if (!_m_isDragMoved && _m_onClick && _m_weaponId > 0) {
		_m_onClick(_m_weaponId);
	}
}

// 创建节点内容：item底图 + 弓箭预览 + 武器名文本 + 锁 + 使用中文本
void PopupWeaponItem::_createNodes()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	const float nodeWidth = node->getSize().getWidth();
	const float nodeHeight = node->getSize().getHeight();

	// item底图(签到item同款行底图，尺寸=节点尺寸，首个UISprite)
	_m_sprite = dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"));
	if (_m_sprite) {
		// _m_sprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(_m_sprite, "images/home/home-atlas.atlas#popup-signin-item-r1.png", true); // 行底图非预载，异步加载
		_m_sprite->setColor(kColorWhite[0], kColorWhite[1], kColorWhite[2], kColorWhite[3]);
	}

	// Bow：弓(同弹窗预览区:与箭中心重叠,旋转+50°朝右上)，整体位置偏上避开底部名称
	_m_bowNode = new Boo::Node2D("Bow");
	node->addChild(_m_bowNode);
	_m_bowNode->setPosition(0.0f, 15.0f, 0.0f);
	_m_bowNode->setSize(30.0f, 95.0f); // setData中按武器配表宽高比例刷新
	_m_bowNode->setAnchor(0.5f, 0.5f);
	_m_bowNode->setEulerAngles(0.0f, 0.0f, 50.0f); // 朝右上角50°
	_m_bowSprite = dynamic_cast<Boo::UISprite*>(_m_bowNode->addComponent("UISprite"));
	if (_m_bowSprite) {
		// _m_bowSprite->setMaterial("shader/ui.mtl");
		_m_bowSprite->setSizeMode(Boo::ESizeMode::Custom);
	}

	// Arrow：配套技能箭(与弓同位置同角度,中心重叠)
	_m_arrowNode = new Boo::Node2D("Arrow");
	node->addChild(_m_arrowNode);
	_m_arrowNode->setPosition(0.0f, 15.0f, 0.0f);
	_m_arrowNode->setSize(95.0f, 16.0f);
	_m_arrowNode->setAnchor(0.5f, 0.5f);
	_m_arrowNode->setEulerAngles(0.0f, 0.0f, 50.0f);
	_m_arrowSprite = dynamic_cast<Boo::UISprite*>(_m_arrowNode->addComponent("UISprite"));
	if (_m_arrowSprite) {
		// _m_arrowSprite->setMaterial("shader/ui.mtl");
		_m_arrowSprite->setSizeMode(Boo::ESizeMode::Custom);
	}

	// Name：武器名文本(靠下边界，fs30纯黑)，setData中刷新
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

	// Lock：锁图标(36x36,右上角,未解锁时显示，同称号item)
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

    // Selection frame and corner tab are separate overlays, leaving the artwork untinted.
    auto* selection = new Boo::Node2D("SelectionFrame");
    node->addChild(selection);
    selection->setAnchor(0.5f,0.5f); selection->setSize(nodeWidth+8.0f,nodeHeight+8.0f);
    auto* selectionSprite=dynamic_cast<Boo::UISprite*>(selection->addComponent("UISprite"));
    selectionSprite->setSizeMode(Boo::ESizeMode::Custom);
    SpriteResource::apply(selectionSprite,"images/home/weapon-selected-frame.png",true);
    selection->setActive(false);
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
		_m_stateText->setColor(TextColors::Normal);
		_m_stateText->setText("使用中");
	}
	stateNode->setActive(false);
}

void PopupWeaponItem::setData(int weaponId)
{
	_m_weaponId = weaponId;

	const WeaponConfig* config = GlobalConfig::getWeaponConfig(weaponId);

	// 弓：贴图+按配表宽高比例定尺寸(高95,避免拉伸,同预览区逻辑)
	if (_m_bowSprite && _m_bowNode) {
		if (config && !config->frameIdleRes.empty()) {
			if (config->height > 0.0f && config->width > 0.0f) {
				_m_bowNode->setSize(95.0f * config->width / config->height, 95.0f);
			}
			SpriteResource::apply(_m_bowSprite, config->frameIdleRes, true); // 武器图非预载，异步加载
			_m_bowNode->setActive(true);
		} else {
			_m_bowNode->setActive(false); // 无武器配置时隐藏
		}
	}

	// 箭：配套技能箭(序列帧技能无单图时隐藏,同预览区逻辑)
	if (_m_arrowSprite && _m_arrowNode) {
		if (config && config->skill.isFrame == 0 && !config->skill.frameRes.empty()) {
			SpriteResource::apply(_m_arrowSprite, config->skill.frameRes, true); // 技能箭图非预载，异步加载
			_m_arrowNode->setActive(true);
		} else {
			_m_arrowNode->setActive(false);
		}
	}

	// 武器名
	if (_m_nameText) {
		_m_nameText->setText(config ? config->name : "");
	}
}

void PopupWeaponItem::setClickCallback(std::function<void(int)> callback)
{
	_m_onClick = callback;
}

void PopupWeaponItem::setSelected(bool selected)
{
	_m_selected = selected;
	_refreshDisplay();
}

void PopupWeaponItem::setLocked(bool locked)
{
	_m_locked = locked;
	_refreshDisplay();
}

void PopupWeaponItem::setInUse(bool inUse)
{
	_m_inUse = inUse;
	_refreshDisplay();
}

// 按状态刷新：底图颜色(选中绿/未解锁暗/默认白) + 右上角显示(使用中文本/锁图标)
void PopupWeaponItem::_refreshDisplay()
{
	if (_m_sprite) {
		const float* color = kColorWhite;
		if (_m_locked) {
			color = kColorLocked;
		}
		_m_sprite->setColor(color[0], color[1], color[2], color[3]);
	}

	for(auto* child:_node->getChildren()) {
        if(child->getName()=="SelectionFrame") child->setActive(_m_selected);
    }
    // 右上角：选中标记优先显示
	if (_m_lockNode) {
		_m_lockNode->setActive(_m_locked && !_m_inUse && !_m_selected);
	}
	Boo::Node2D* stateNode = dynamic_cast<Boo::Node2D*>(_m_stateText ? _m_stateText->getNode() : nullptr);
	if (stateNode) {
		stateNode->setActive(_m_selected || _m_inUse);
        auto* itemNode=dynamic_cast<Boo::Node2D*>(_node);
        stateNode->setPosition(itemNode->getSize().getWidth()/2.0f-38.0f+(_m_selected?10.0f:0.0f),
            itemNode->getSize().getHeight()/2.0f-21.0f+(_m_selected?6.0f:0.0f),0);
        _m_stateText->setText(_m_selected?"已选":"使用中");
        _m_stateText->setColor(_m_selected?TextColors::White:TextColors::Positive);
	}
}
