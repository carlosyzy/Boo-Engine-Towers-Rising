#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "popup-task-item.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include "core/font/bmfont-manager.h"
#include <algorithm>

// item布局尺寸(item根节点566x117由父弹窗创建)
static const float kProgressWidth = 273.0f;   // 进度条总宽
static const float kProgressHeight = 14.0f;   // 进度条高

PopupTaskItem::PopupTaskItem(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_ndDescText(nullptr)
	, _m_ndProgress(nullptr)
	, _m_ndProgressFill(nullptr)
	, _m_ndBtnClaim(nullptr)
	, _m_ndBtnText(nullptr)
{
}

PopupTaskItem::~PopupTaskItem() {}

void PopupTaskItem::OnAwake()
{
	_createNodes();
}

void PopupTaskItem::OnEnable() {}

void PopupTaskItem::Update(float deltaTime) {}

void PopupTaskItem::LateUpdate(float deltaTime) {}

void PopupTaskItem::OnDisable() {}

void PopupTaskItem::OnDestroy()
{
}

// =========================================================================
// 节点创建：id/描述/进度条/领取按钮
// =========================================================================

void PopupTaskItem::_createNodes()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// item底图(默认a底图，父弹窗按奇偶覆盖为a/b底图，半透明0.5)——先隐藏(图本身仅含一条底线)
	// Boo::UISprite* itemSprite = dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"));
	// if (itemSprite) {
	// 	itemSprite->setMaterial("shader/ui.mtl");
	// 	SpriteResource::apply(itemSprite, "images/home/popup-task-item-a.png", true);
	// 	itemSprite->setAlpha(0.5f);
	// }

	// IdText：条目序号(fs72,纯黑,item整体高度居中,左对齐距item左边缘16px)
	Boo::Node2D* idNode = new Boo::Node2D("IdText");
	node->addChild(idNode);
	idNode->setPosition(-267.0f, 0.0f, 0.0f);
	idNode->setSize(80.0f, 90.0f);
	idNode->setAnchor(0.0f, 0.5f);
	Boo::UIBMFontText* idText = dynamic_cast<Boo::UIBMFontText*>(idNode->addComponent("UIBMFontText"));
	if (idText) {
		// idText->setMaterial("shader/ui.mtl");
		idText->setBMFont("fonts/ink.fnt");
		idText->setSize(54);
		idText->setLineHeight(54);
		idText->setColor(TextColors::Normal);
		idText->setText("1");
	}

	// DescText：字体按中心排版，setData按实测宽度计算中心以实现左对齐。
	_m_ndDescText = new Boo::Node2D("DescText");
	node->addChild(_m_ndDescText);
	_m_ndDescText->setPosition(-232.0f, 12.0f, 0.0f);
	_m_ndDescText->setSize(400.0f, 60.0f);
	_m_ndDescText->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* descText = dynamic_cast<Boo::UIBMFontText*>(_m_ndDescText->addComponent("UIBMFontText"));
	if (descText) {
		// descText->setMaterial("shader/ui.mtl");
		descText->setBMFont("fonts/ink.fnt");
		descText->setSize(36);
		descText->setLineHeight(36);
		descText->setColor(TextColors::Normal);
		descText->setText("");
	}

	// Progress：进度条容器(第二行，左边缘-232与描述左对齐，Bg底图+Fill填充)
	_m_ndProgress = new Boo::Node2D("Progress");
	node->addChild(_m_ndProgress);
	_m_ndProgress->setPosition(-95.5f, -22.0f, 0.0f);
	_m_ndProgress->setSize(kProgressWidth, kProgressHeight);
	_m_ndProgress->setAnchor(0.5f, 0.5f);

	Boo::Node2D* progressBg = new Boo::Node2D("Bg");
	_m_ndProgress->addChild(progressBg);
	progressBg->setPosition(0.0f, 0.0f, 0.0f);
	progressBg->setSize(kProgressWidth, kProgressHeight);
	progressBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite* progressBgSprite = dynamic_cast<Boo::UISprite*>(progressBg->addComponent("UISprite"));
	if (progressBgSprite) {
		// progressBgSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(progressBgSprite, "images/home/home-atlas.atlas#popup-task-progress-bg.png", true);
	}

	_m_ndProgressFill = new Boo::Node2D("Fill");
	_m_ndProgress->addChild(_m_ndProgressFill);
	_m_ndProgressFill->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndProgressFill->setSize(0.0f, kProgressHeight);
	_m_ndProgressFill->setAnchor(0.5f, 0.5f);
	Boo::UISprite* fillSprite = dynamic_cast<Boo::UISprite*>(_m_ndProgressFill->addComponent("UISprite"));
	if (fillSprite) {
		// fillSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(fillSprite, "images/home/home-atlas.atlas#popup-task-progress-fill.png", true);
	}

	// BtnClaim：领取按钮(98.4x52.5，三次共缩小27%)
	_m_ndBtnClaim = new Boo::Node2D("BtnClaim");
	node->addChild(_m_ndBtnClaim);
	_m_ndBtnClaim->setPosition(197.5f, 2.0f, 0.0f);
	_m_ndBtnClaim->setSize(98.4f, 52.5f);
	_m_ndBtnClaim->setAnchor(0.5f, 0.5f);
	Boo::UISprite* btnSprite = dynamic_cast<Boo::UISprite*>(_m_ndBtnClaim->addComponent("UISprite"));
	if (btnSprite) {
		// btnSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(btnSprite, "images/home/home-atlas.atlas#popup-btn-claim-gray.png", true);
	}

	_m_ndBtnText = new Boo::Node2D("Text");
	_m_ndBtnClaim->addChild(_m_ndBtnText);
	_m_ndBtnText->setPosition(0.0f, 1.0f, 0.0f);
	_m_ndBtnText->setSize(135.0f, 60.0f);
	_m_ndBtnText->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* btnText = dynamic_cast<Boo::UIBMFontText*>(_m_ndBtnText->addComponent("UIBMFontText"));
	if (btnText) {
		// btnText->setMaterial("shader/ui.mtl");
		btnText->setBMFont("fonts/ink.fnt");
		btnText->setSize(38);
		btnText->setLineHeight(38);
		btnText->setColor(TextColors::Normal);
		btnText->setText("未完成");
	}

	// 点击领取：已完成且未领取时触发回调
	_m_ndBtnClaim->addComponent("UIButton");
	Boo::UIButton* btn = dynamic_cast<Boo::UIButton*>(_m_ndBtnClaim->getComponent("UIButton"));
	btn->setType(Boo::EUIButtonType::Scale);
	if (btn) {
		btn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			bool done = _m_data.targetProgress > 0 && _m_data.curProgress >= _m_data.targetProgress;
			if (done && !_m_data.claimed && _m_onClaim) {
				Boo::audioManager->playSound("audios/button.mp3");
				LOGI("[TowersRising:PopupTaskItem]::claim task %d", _m_data.id);
				_m_onClaim(_m_data.id);
			}
		});
	}
}

// =========================================================================
// 数据刷新：id/描述/进度条/按钮状态
// =========================================================================

void PopupTaskItem::setData(const PopupTaskItemData& data, std::function<void(int)> onClaim, int index)
{
	_m_data = data;
	_m_onClaim = onClaim;

	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// 条目序号(从1开始递增，未传时回落任务id)
	Boo::Node2D* idNode = dynamic_cast<Boo::Node2D*>(node->getChildByName("IdText"));
	Boo::UIBMFontText* idText = dynamic_cast<Boo::UIBMFontText*>(idNode ? idNode->getComponent("UIBMFontText") : nullptr);
	if (idText) {
		idText->setText(std::to_string(index > 0 ? index : data.id));
		// 序号保持距条目左边缘16px；字体以节点中心排版。
		idNode->setPosition(-267.0f + idNode->getSize().getWidth() / 2.0f, 0.0f, 0.0f);
	}

	// 描述和进度数字共用一行，按字体真实宽度排版，预留序号与领取按钮的间距。
	Boo::UIBMFontText* descText = dynamic_cast<Boo::UIBMFontText*>(_m_ndDescText ? _m_ndDescText->getComponent("UIBMFontText") : nullptr);
	if (descText) {
		descText->setText(data.desc + "　" + std::to_string(data.curProgress) + "/" + std::to_string(data.targetProgress));
		if (descText->getBMFont()) {
			const float gap = 16.0f;
			const float progressLeft = _m_ndProgress->getPosition().getX() - kProgressWidth / 2.0f;
			const float idRight = idNode ? idNode->getPosition().getX() + idNode->getSize().getWidth() / 2.0f : progressLeft - gap;
			const float left = std::max(progressLeft, idRight + gap);
			const float right = _m_ndBtnClaim->getPosition().getX() - _m_ndBtnClaim->getSize().getWidth() / 2.0f - gap;
			const float availableWidth = right - left;
			float width = 0.0f, height = 0.0f;
			int fontSize = 36;
			for (;;) {
				Boo::BMFontManager::getInstance()->getTextSize(
					descText->getText(), fontSize, fontSize, descText->getBMFont(), width, height);
				if (width <= availableWidth || fontSize <= 1) break;
				--fontSize;
			}
			descText->setSize(fontSize);
			descText->setLineHeight(fontSize);
			_m_ndDescText->setPosition(left + width / 2.0f, 12.0f, 0.0f);
		}
	}

	// 进度条：填充宽度=总宽*进度比例(封顶1)，左对齐
	float ratio = data.targetProgress > 0 ? (float)data.curProgress / (float)data.targetProgress : 0.0f;
	if (ratio > 1.0f) ratio = 1.0f;
	if (ratio < 0.0f) ratio = 0.0f;
	if (_m_ndProgressFill) {
		float w = kProgressWidth * ratio;
		_m_ndProgressFill->setSize(w, kProgressHeight);
		// 左对齐：中心x = -总宽/2 + w/2
		_m_ndProgressFill->setPosition(-kProgressWidth / 2.0f + w / 2.0f, 0.0f, 0.0f);
	}

	// 按钮状态：已领取=灰图"已领取"，完成未领取=红图"领取"，未完成=灰图"未完成"
	bool done = data.targetProgress > 0 && data.curProgress >= data.targetProgress;
	Boo::UISprite* btnSprite = dynamic_cast<Boo::UISprite*>(_m_ndBtnClaim ? _m_ndBtnClaim->getComponent("UISprite") : nullptr);
	if (btnSprite) {
		if (done && !data.claimed) {
			SpriteResource::apply(btnSprite, "images/home/home-atlas.atlas#popup-btn-claim.png", true);
		} else {
			SpriteResource::apply(btnSprite, "images/home/home-atlas.atlas#popup-btn-claim-gray.png", true);
		}
	}
	Boo::UIBMFontText* btnText = dynamic_cast<Boo::UIBMFontText*>(_m_ndBtnText ? _m_ndBtnText->getComponent("UIBMFontText") : nullptr);
	if (btnText) {
        btnText->setColor(done && !data.claimed?TextColors::White:TextColors::Normal);
		if (data.claimed) {
			btnText->setText("已领取");
		} else if (done) {
			btnText->setText("领取");
		} else {
			btnText->setText("未完成");
		}
	}
}
