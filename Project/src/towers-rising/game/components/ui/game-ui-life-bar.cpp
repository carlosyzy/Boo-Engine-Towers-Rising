#include "game-ui-life-bar.h"
#include "../game-mgr.h"
#include "../../../core/sprite-resource.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include <cmath>
#include <algorithm>

// 生命条尺寸(与life-panel.png一致221x18)，内条(life-bar.png)211x9居中
static const float kBarWidth = 221.0f;
static const float kBarHeight = 18.0f;
static const float kInnerWidth = 211.0f;
static const float kInnerHeight = 9.0f;
static const float kInnerOffsetX = (kBarWidth - kInnerWidth) * 0.5f;   // 内条距底框左边距
static const float kBarOffsetY = 6.0f;                                 // 生命条与实体头顶的间距
// 白条渐变收缩速度(进度/秒)
static const float kWhiteSpeed = 1.5f;

GameUILifeBar::GameUILifeBar(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_node(nullptr)
	, _m_followNode(nullptr)
	, _m_panelNode(nullptr)
	, _m_whiteNode(nullptr)
	, _m_colorNode(nullptr)
	, _m_innerW(kInnerWidth)
	, _m_innerH(kInnerHeight)
	, _m_innerOffsetX(kInnerOffsetX)
	, _m_autoOffset(true)
	, _m_offsetY(0.0f)
	, _m_whiteRatio(1.0f)
	, _m_targetRatio(1.0f)
	, _m_shown(false)
{
}

GameUILifeBar::~GameUILifeBar() {}

void GameUILifeBar::OnAwake()
{
	_m_node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!_m_node) return;

	_m_node->setSize(kBarWidth, kBarHeight);
	_m_node->setAnchor(0.5f, 0.5f);

	// 第一层：底框
	_m_panelNode = new Boo::Node2D("Panel");
	_m_panelNode->setPosition(0.0f, 0.0f, 0.0f);
	_m_panelNode->setAnchor(0.5f, 0.5f);
	_m_panelNode->setSize(kBarWidth, kBarHeight);
	_m_node->addChild(_m_panelNode);
	Boo::UISprite* panelSprite = dynamic_cast<Boo::UISprite*>(_m_panelNode->addComponent("UISprite"));
	if (panelSprite) {
		panelSprite->setSizeMode(Boo::ESizeMode::Custom);
		// panelSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(panelSprite, "images/game/game-atlas.atlas#life-panel.png");
	}

	// 第二层：白条(左对齐，宽度按血量比例收缩)
	_m_whiteNode = new Boo::Node2D("White");
	_m_whiteNode->setPosition(0.0f, 0.0f, 0.0f);
	_m_whiteNode->setAnchor(0.5f, 0.5f);
	_m_whiteNode->setSize(kInnerWidth, kInnerHeight);
	_m_node->addChild(_m_whiteNode);
	Boo::UISprite* whiteSprite = dynamic_cast<Boo::UISprite*>(_m_whiteNode->addComponent("UISprite"));
	if (whiteSprite) {
		whiteSprite->setSizeMode(Boo::ESizeMode::Custom);
		// whiteSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(whiteSprite, "images/game/game-atlas.atlas#life-bar.png");
	}

	// 第三层：色条(叠在白条之上，受击时立即收缩露出白条)
	_m_colorNode = new Boo::Node2D("Color");
	_m_colorNode->setPosition(0.0f, 0.0f, 0.0f);
	_m_colorNode->setAnchor(0.5f, 0.5f);
	_m_colorNode->setSize(kInnerWidth, kInnerHeight);
	_m_node->addChild(_m_colorNode);
	Boo::UISprite* colorSprite = dynamic_cast<Boo::UISprite*>(_m_colorNode->addComponent("UISprite"));
	if (colorSprite) {
		colorSprite->setSizeMode(Boo::ESizeMode::Custom);
		// colorSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(colorSprite, "images/game/game-atlas.atlas#life-bar.png");
	}
}

void GameUILifeBar::OnEnable() {}

// 白条渐变收缩到目标进度
void GameUILifeBar::Update(float deltaTime)
{
	if (!GameMgr::applyBattleTime(deltaTime)) return;
	float diff = _m_targetRatio - _m_whiteRatio;
	if (std::fabs(diff) > 0.0005f) {
		float step = kWhiteSpeed * deltaTime;
		if (std::fabs(diff) <= step) {
			_m_whiteRatio = _m_targetRatio;
		} else {
			_m_whiteRatio += (diff > 0.0f ? step : -step);
		}
		_updateBars();
	}
}

// 每帧跟随实体节点位置，放在LateUpdate保证使用实体本帧最终位置
void GameUILifeBar::LateUpdate(float deltaTime)
{
	if (!GameMgr::applyBattleTime(deltaTime)) return;
	_updatePosition();
}

void GameUILifeBar::OnDisable() {}

void GameUILifeBar::OnDestroy()
{
	_m_node = nullptr;
	_m_followNode = nullptr;
	_m_panelNode = nullptr;
	_m_whiteNode = nullptr;
	_m_colorNode = nullptr;
}

// 初始化：跟随节点与色条颜色(玩家/建筑物绿色，怪物红色)
void GameUILifeBar::init(Boo::Node2D* followNode, bool green)
{
	_m_followNode = followNode;

	// 初始位置(首次显示前由setHp激活，激活后LateUpdate每帧跟随)
	_updatePosition();

	// 色条颜色：绿色(0.2,0.9,0.2)/红色(1,0.15,0.15)
	if (_m_colorNode) {
		Boo::UISprite* sprite = dynamic_cast<Boo::UISprite*>(_m_colorNode->getComponent("UISprite"));
		if (sprite) {
			if (green) {
				sprite->setColor(0.2f, 0.9f, 0.2f, 1.0f);
			} else {
				sprite->setColor(1.0f, 0.15f, 0.15f, 1.0f);
			}
		}
	}
}

// 调整生命条尺寸：底框与内条按比例缩放，内条位置/宽度同步刷新
void GameUILifeBar::setBarSize(float w, float h)
{
	if (!_m_node) return;

	_m_node->setSize(w, h);
	if (_m_panelNode) {
		_m_panelNode->setSize(w, h);
	}

	// 保留原图底框与内条比例；跟拍放大后边距仍与底框一致。
	_m_innerW = std::max(w, 0.0f) * kInnerWidth / kBarWidth;
	_m_innerH = std::max(h, 0.0f) * kInnerHeight / kBarHeight;
	_m_innerOffsetX = (w - _m_innerW) * 0.5f;

	_updateBars();
}

// 设置固定Y偏移(相对实体坐标)，如建筑物+150；设置后不再使用头顶自动偏移
void GameUILifeBar::setCustomOffsetY(float y)
{
	_m_autoOffset = false;
	_m_offsetY = y;
	_updatePosition();
}

// 按跟随节点位置刷新生命条位置：
// 自动偏移：实体头顶偏上(节点高度一半+条高一半+间距)
// 固定偏移：实体坐标+_m_offsetY(如建筑物)
void GameUILifeBar::_updatePosition()
{
	if (!_m_node || !_m_followNode) return;

	float x = _m_followNode->getPosition().getX();
	float y = _m_followNode->getPosition().getY();
	if (_m_autoOffset) {
		float h = _m_followNode->getSize().getHeight();
		float barH = _m_node->getSize().getHeight();
		y += h * 0.5f + barH * 0.5f + kBarOffsetY;
	} else {
		y += _m_offsetY;
	}
	_m_node->setPosition(x, y, 0.0f);
}

// 设置生命条显隐(玩家死亡期间隐藏，复活后恢复显示)
void GameUILifeBar::setBarVisible(bool visible)
{
	if (_m_node) {
		_m_node->setActive(visible);
	}
}

// 更新血量显示：首次调用激活显示，之后一直显示
void GameUILifeBar::setHp(int hp, int maxHp)
{
	// 目标进度(0~1)
	if (maxHp > 0) {
		_m_targetRatio = std::max(0.0f, std::min(1.0f, (float)hp / (float)maxHp));
	} else {
		_m_targetRatio = 0.0f;
	}

	// 首次受击：激活显示，白条从满血进度开始渐变收缩到目标进度
	if (!_m_shown) {
		_m_shown = true;
		_m_whiteRatio = 1.0f;
		if (_m_node) {
			_m_node->setActive(true);
		}
	}
	// 色条立即变化到最终进度，白条随后渐变收缩
	_updateBars();
}

// 按进度刷新白条/色条宽度(左对齐，宽度=内条宽*进度)
void GameUILifeBar::_updateBars()
{
	if (!_m_node) return;
	// 中心锚点使位置和尺寸使用同一套父级缩放，避免裁决放大时锚点偏移未缩放。
	// 随宽度移动中心，确保红条和白条始终从底框内侧同一个左边缘开始。
	const float left = -_m_node->getSize().getWidth() * 0.5f + _m_innerOffsetX;
	if (_m_colorNode) {
		const float width = _m_innerW * _m_targetRatio;
		_m_colorNode->setPosition(left + width * 0.5f, 0.0f, 0.0f);
		_m_colorNode->setSize(width, _m_innerH);
	}
	if (_m_whiteNode) {
		const float width = _m_innerW * _m_whiteRatio;
		_m_whiteNode->setPosition(left + width * 0.5f, 0.0f, 0.0f);
		_m_whiteNode->setSize(width, _m_innerH);
	}
}
