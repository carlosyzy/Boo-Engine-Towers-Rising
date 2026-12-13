#include "../../global/text-colors.h"
#include "ui-toast.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"

// 提示条目布局常量
static const float kTipWidth = 520.0f;     // 提示节点宽度
static const float kTipHeight = 45.0f;     // 提示节点高度
static const float kTipGap = 5.0f;         // 条目间隔
static const float kTipStartY = 150.0f;    // 第一条(最上)的y坐标
static const float kTipLiveTime = 1.0f;    // 每条提示存在时间(秒)
static const float kTipMoveDuration = 0.15f; // 到期后下方条目上移动画时长(秒)

UIToast::UIToast(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
{
}

UIToast::~UIToast() {}

void UIToast::OnAwake()
{
	// 不预创建提示节点，showTips时按需创建+池复用
}

void UIToast::OnEnable() {}

void UIToast::Update(float deltaTime)
{
	if (_m_showItems.empty()) return;

	// 倒计时，到期的隐藏进可用池(不从场景移除)
	bool removed = false;
	for (auto it = _m_showItems.begin(); it != _m_showItems.end(); ) {
		// 位移动画：向上平滑滑向targetY(smoothstep)
		if (it->moveTime >= 0.0f) {
			it->moveTime += deltaTime;
			float t = it->moveTime / kTipMoveDuration;
			if (t >= 1.0f) {
				t = 1.0f;
				it->moveTime = -1.0f;
			}
			float s = t * t * (3.0f - 2.0f * t);
			float y = it->moveFromY + (it->targetY - it->moveFromY) * s;
			it->node->setPosition(0.0f, y, 0.0f);
		}

		it->liveTime -= deltaTime;
		if (it->liveTime <= 0.0f) {
			it->node->setActive(false);
			_m_poolNodes.push_back(it->node);
			it = _m_showItems.erase(it);
			removed = true;
		} else {
			++it;
		}
	}

	// 有到期则重算目标位置，下方的以动画上移
	if (removed) {
		_relayout();
	}
}

void UIToast::LateUpdate(float deltaTime) {}

void UIToast::OnDisable() {}

void UIToast::OnDestroy()
{
	_m_showItems.clear();
	_m_poolNodes.clear();
}

// =========================================================================
// 显示提示：优先池复用，挂到显示数组末尾，立即弹出并占位
// =========================================================================

void UIToast::showTips(const std::string& text)
{
	Boo::Node2D* tip = _acquireTipNode();
	if (!tip) return;

	// 刷新文本
	Boo::Node* textNode = tip->getChildByName("Text");
	Boo::UIBMFontText* tipText = textNode ? dynamic_cast<Boo::UIBMFontText*>(textNode->getComponent("UIBMFontText")) : nullptr;
	if (tipText) {
		tipText->setText(text);
	}

	tip->setActive(true);

	// 新条目直接放到队尾目标位置(不参与位移动画)
	FTipItem item;
	item.node = tip;
	item.liveTime = kTipLiveTime;
	item.targetY = kTipStartY - (float)_m_showItems.size() * (kTipHeight + kTipGap);
	item.moveFromY = item.targetY;
	item.moveTime = -1.0f;
	tip->setPosition(0.0f, item.targetY, 0.0f);
	_m_showItems.push_back(item);

	// 其余条目目标位置重算(新增到队尾不影响已有序号)
	_relayout();
}

// =========================================================================
// 提示节点创建与池取用
// =========================================================================

Boo::Node2D* UIToast::_createTipNode()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return nullptr;

	// tip：提示条目(初始隐藏，showTips时激活并设置位置)
	Boo::Node2D* tip = new Boo::Node2D("tip");
	tip->setSize(kTipWidth, kTipHeight);
	tip->setAnchor(0.5f, 0.5f);
	node->addChild(tip);

	// Mask：同尺寸黑色半透明遮罩(纯装饰，不挂按钮不拦截事件)
	Boo::Node2D* mask = new Boo::Node2D("Mask");
	mask->setPosition(0.0f, 0.0f, 0.0f);
	mask->setSize(kTipWidth, kTipHeight);
	mask->setAnchor(0.5f, 0.5f);
	tip->addChild(mask);
	Boo::UISprite* maskSprite = dynamic_cast<Boo::UISprite*>(mask->addComponent("UISprite"));
	if (maskSprite) {
		// maskSprite->setMaterial("shader/ui.mtl");
		maskSprite->setTexture(Boo::AssetBuiltinTexture::Default);
		maskSprite->setColor(0.0f, 0.0f, 0.0f, 0.8f);
	}

	// Text：提示文本(白色，ink字库)
	Boo::Node2D* textNode = new Boo::Node2D("Text");
	textNode->setPosition(0.0f, 0.0f, 0.0f);
	textNode->setSize(kTipWidth, kTipHeight);
	textNode->setAnchor(0.5f, 0.5f);
	tip->addChild(textNode);
	Boo::UIBMFontText* text = dynamic_cast<Boo::UIBMFontText*>(textNode->addComponent("UIBMFontText"));
	if (text) {
		// text->setMaterial("shader/ui.mtl");
		text->setBMFont("fonts/ink.fnt");
		text->setSize(36);
		text->setLineHeight(36);
		text->setColor(TextColors::White);
	}

	tip->setActive(false);
	return tip;
}

Boo::Node2D* UIToast::_acquireTipNode()
{
	// 优先从可用池取
	if (!_m_poolNodes.empty()) {
		Boo::Node2D* tip = _m_poolNodes.back();
		_m_poolNodes.pop_back();
		return tip;
	}
	// 池空则新建
	return _createTipNode();
}

// =========================================================================
// 布局：显示数组第i条目标 y = 150 - i*(45+5)，头部最上；
// 到期移除后位置有差的条目启动上移动画(Update中推进)
// =========================================================================

void UIToast::_relayout()
{
	for (size_t i = 0; i < _m_showItems.size(); ++i) {
		FTipItem& item = _m_showItems[i];
		float targetY = kTipStartY - (float)i * (kTipHeight + kTipGap);
		item.targetY = targetY;
		float curY = item.node->getPosition().getY();
		if (curY - targetY > 0.5f || targetY - curY > 0.5f) {
			// 位置有差：从当前位置开始位移动画
			item.moveFromY = curY;
			item.moveTime = 0.0f;
		} else {
			item.node->setPosition(0.0f, targetY, 0.0f);
			item.moveTime = -1.0f;
		}
	}
}
