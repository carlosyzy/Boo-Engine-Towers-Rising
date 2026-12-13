#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "popup-signin-item.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include "../../../global/global-data.h"
#include "../../../global/global-config.h"
#include "../../home-entity.h"
#include "../home-ui.h"

// 底色：未到=白(不染色)、今日焦点/今日可签=绿、已签(非焦点)=灰
static constexpr float kRewardIconSize = 64.0f;

static const float kColorWhite[4]     = {1.0f, 1.0f, 1.0f, 1.0f};
static const float kColorClaimable[4] = {0.16f, 0.55f, 0.28f, 1.0f};
static const float kColorClaimed[4]   = {0.75f, 0.75f, 0.75f, 1.0f};

PopupSignInItem::PopupSignInItem(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_ndIdText(nullptr)
	, _m_ndClaimedMask(nullptr)
	, _m_ndRewards(nullptr)
	, _m_sprite(nullptr)
{
	for (int i = 0; i < kMaxRewardUnits; i++) {
		_m_rewardIcons[i] = nullptr;
		_m_rewardTexts[i] = nullptr;
	}
}

PopupSignInItem::~PopupSignInItem() {}

void PopupSignInItem::OnAwake()
{
	_createNodes();
}

void PopupSignInItem::OnEnable() {}

void PopupSignInItem::Update(float deltaTime) {}

void PopupSignInItem::LateUpdate(float deltaTime) {}

void PopupSignInItem::OnDisable() {}

void PopupSignInItem::OnDestroy()
{
}

// =========================================================================
// 节点创建：签到日/图标/数量 + 点击
// =========================================================================

void PopupSignInItem::_createNodes()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// item底图(默认图，父级创建节点后覆盖为行底图/大格底图；初始白色，setData时按三态染色)
	_m_sprite = dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"));
	if (_m_sprite) {
		// _m_sprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(_m_sprite, Boo::AssetBuiltinTexture::Default);
		_m_sprite->setColor(kColorWhite[0], kColorWhite[1], kColorWhite[2], kColorWhite[3]);
	}

	// IdText：签到日(普通格"第N天"fs40@(0,49)，setData按id分支覆盖，#282820)
	_m_ndIdText = new Boo::Node2D("IdText");
	node->addChild(_m_ndIdText);
	_m_ndIdText->setPosition(0.0f, 49.0f, 0.0f);
	_m_ndIdText->setSize(140.0f, 55.0f);
	_m_ndIdText->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* idText = dynamic_cast<Boo::UIBMFontText*>(_m_ndIdText->addComponent("UIBMFontText"));
	if (idText) {
		// idText->setMaterial("shader/ui.mtl");
		idText->setBMFont("fonts/ink.fnt");
		idText->setSize(40);
		idText->setLineHeight(40);
		idText->setColor(TextColors::Normal);
		idText->setText("第1天");
	}

	// Rewards：奖励容器(预创建4个单元Icon+CountText，setData按rewards数量显示/隐藏)
	_m_ndRewards = new Boo::Node2D("Rewards");
	node->addChild(_m_ndRewards);
	_m_ndRewards->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndRewards->setSize(140.0f, 180.0f);
	_m_ndRewards->setAnchor(0.5f, 0.5f);
	for (int i = 0; i < kMaxRewardUnits; i++) {
		char unitName[32];
		snprintf(unitName, sizeof(unitName), "Reward%d", i + 1);
		Boo::Node2D* unit = new Boo::Node2D(unitName);
		_m_ndRewards->addChild(unit); // 后创建的渲染在上层(并排微重叠时后一个压前一个)
		unit->setPosition(0.0f, 0.0f, 0.0f);
		unit->setSize(80.0f, 120.0f);
		unit->setAnchor(0.5f, 0.5f);

		// Icon：奖励图标(统一64x64，纹理由全局奖励映射获取)
		Boo::Node2D* iconNode = new Boo::Node2D("Icon");
		unit->addChild(iconNode);
		iconNode->setPosition(0.0f, 0.0f, 0.0f);
		iconNode->setSize(kRewardIconSize, kRewardIconSize);
		iconNode->setAnchor(0.5f, 0.5f);
		Boo::UISprite* iconSprite = dynamic_cast<Boo::UISprite*>(iconNode->addComponent("UISprite"));
		if (iconSprite) {
			// iconSprite->setMaterial("shader/ui.mtl");
			SpriteResource::apply(iconSprite, Boo::AssetBuiltinTexture::Default);
		}
		_m_rewardIcons[i] = iconNode;

		// CountText：数量"xN"(字号/位置setData按档位设置)
		Boo::Node2D* textNode = new Boo::Node2D("CountText");
		unit->addChild(textNode);
		textNode->setPosition(0.0f, 0.0f, 0.0f);
		textNode->setSize(140.0f, 60.0f);
		textNode->setAnchor(0.5f, 0.5f);
		Boo::UIBMFontText* countText = dynamic_cast<Boo::UIBMFontText*>(textNode->addComponent("UIBMFontText"));
		if (countText) {
			// countText->setMaterial("shader/ui.mtl");
			countText->setBMFont("fonts/ink.fnt");
			countText->setSize(43);
			countText->setLineHeight(43);
			countText->setColor(TextColors::Normal);
			countText->setText("x0");
		}
		_m_rewardTexts[i] = textNode;

		iconNode->setActive(false);
		textNode->setActive(false);
	}

	// ClaimedMask：已领取遮罩(黑色半透明+白色"已领取"文字，最后创建盖住整格内容，Claimed状态显示)
	// 尺寸取节点实际大小(普通格152x180/第7日大格502x139，父弹窗创建时已设好)
	_m_ndClaimedMask = new Boo::Node2D("ClaimedMask");
	node->addChild(_m_ndClaimedMask);
	const Boo::Size& nodeSize = node->getSize();
	_m_ndClaimedMask->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndClaimedMask->setSize(nodeSize.getWidth(), nodeSize.getHeight());
	_m_ndClaimedMask->setAnchor(0.5f, 0.5f);
	Boo::UISprite* maskSprite = dynamic_cast<Boo::UISprite*>(_m_ndClaimedMask->addComponent("UISprite"));
	if (maskSprite) {
		// maskSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(maskSprite, Boo::AssetBuiltinTexture::Default);
		maskSprite->setColor(0.0f, 0.0f, 0.0f, 0.5f);
	}
	Boo::Node2D* maskTextNode = new Boo::Node2D("Text");
	_m_ndClaimedMask->addChild(maskTextNode);
	maskTextNode->setPosition(0.0f, 0.0f, 0.0f);
	maskTextNode->setSize(160.0f, 60.0f);
	maskTextNode->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* maskText = dynamic_cast<Boo::UIBMFontText*>(maskTextNode->addComponent("UIBMFontText"));
	if (maskText) {
		// maskText->setMaterial("shader/ui.mtl");
		maskText->setBMFont("fonts/ink.fnt");
		maskText->setSize(40);
		maskText->setLineHeight(40);
		maskText->setColor(TextColors::Positive);
		maskText->setText("已领取");
	}
	_m_ndClaimedMask->setActive(false);

	// 点击今日可签条目触发回调；不可领取时弹提示
	node->addComponent("UIButton");
	Boo::UIButton* btn = dynamic_cast<Boo::UIButton*>(node->getComponent("UIButton"));
	btn->setType(Boo::EUIButtonType::Scale);
	if (btn) {
		btn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			if (_m_data.state == ESignInState::Claimable && _m_onClaim) {
				Boo::audioManager->playSound("audios/button.mp3");
				LOGI("[TowersRising:PopupSignInItem]::claim day %d", _m_data.id);
				_m_onClaim(_m_data.id);
			} else {
				Boo::audioManager->playSound("audios/button.mp3");
				// 小于记录天数=已领取；大于或等于(未跨天或未到该天)=不可领取
				std::string tip = (_m_data.id < GlobalData::signinDay) ? "已领取" : "不可领取";
				if (HomeEntity::homeUI) {
					HomeEntity::homeUI->showTips(tip);
				}
				LOGI("[TowersRising:PopupSignInItem]::day %d not claimable now", _m_data.id);
			}
		});
	}
}

// =========================================================================
// 数据刷新：签到日/奖励单元/底色
// =========================================================================

void PopupSignInItem::setData(const PopupSignInItemData& data, std::function<void(int)> onClaim)
{
	_m_data = data;
	_m_onClaim = onClaim;

	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// 底色：今日焦点(highlight)或今日可签=绿(白字)，已签(非焦点)=灰，未到=白
	const float* color = kColorWhite;
	const char* textColor = TextColors::Normal;
	if (data.state == ESignInState::Claimable || data.highlight) {
		color = kColorClaimable;
		textColor = TextColors::Normal;
	} else if (data.state == ESignInState::Claimed) {
		color = kColorClaimed;
	}
	if (_m_sprite) {
		_m_sprite->setColor(color[0], color[1], color[2], color[3]);
	}

	Boo::UIBMFontText* idText = dynamic_cast<Boo::UIBMFontText*>(_m_ndIdText ? _m_ndIdText->getComponent("UIBMFontText") : nullptr);
	if (data.id == 7) {
		// 第7日大格布局：IdText"第七天"fs50@(-167,-8)
		if (_m_ndIdText) {
			_m_ndIdText->setPosition(-167.0f, -8.0f, 0.0f);
		}
		if (idText) {
			idText->setSize(50);
			idText->setLineHeight(50);
			idText->setText("第七天");
		}
	} else {
		// 普通格布局：IdText"第N天"fs40@(0,49)
		if (_m_ndIdText) {
			_m_ndIdText->setPosition(0.0f, 49.0f, 0.0f);
		}
		if (idText) {
			idText->setSize(40);
			idText->setLineHeight(40);
			idText->setText("第" + std::to_string(data.id) + "天");
		}
	}
	if (idText) {
		idText->setColor(textColor);
	}

	// 奖励单元(普通格:图标并排+文字多行；大格:每奖励一列图标上文字下,多列并列居中)
	_refreshRewards(textColor);

	// 已领取遮罩：Claimed状态显示(黑半透明盖住整格+白色"已领取"，大格字号加大)
	if (_m_ndClaimedMask) {
		_m_ndClaimedMask->setActive(data.state == ESignInState::Claimed);
		Boo::UIBMFontText* maskText = dynamic_cast<Boo::UIBMFontText*>(_m_ndClaimedMask->getChildByName("Text") ? _m_ndClaimedMask->getChildByName("Text")->getComponent("UIBMFontText") : nullptr);
		if (maskText) {
			int fs = (data.id == 7) ? 50 : 40;
			maskText->setSize(fs);
			maskText->setLineHeight(fs);
		}
	}
}

// 数据绑定与布局分开，普通格和第七天共用同一套图标尺寸及奖励映射。
void PopupSignInItem::_refreshRewards(const char* textColor)
{
	const int count = _m_data.rewards.size() > kMaxRewardUnits
		? kMaxRewardUnits : static_cast<int>(_m_data.rewards.size());

	for (int i = 0; i < kMaxRewardUnits; ++i) {
		Boo::Node2D* iconNode = _m_rewardIcons[i];
		Boo::Node2D* textNode = _m_rewardTexts[i];
		if (!iconNode || !textNode) continue;

		const BaseRewardConfig* config = i < count
			? GlobalConfig::getBaseRewardConfig(_m_data.rewards[i].itemId) : nullptr;
		iconNode->setActive(config != nullptr);
		textNode->setActive(config != nullptr);
		if (!config) continue;

		iconNode->setSize(kRewardIconSize, kRewardIconSize);
		Boo::UISprite* iconSprite = dynamic_cast<Boo::UISprite*>(iconNode->getComponent("UISprite"));
		if (iconSprite) {
			SpriteResource::apply(iconSprite, config->icon, true); // 奖励图标非预载，异步加载
		}
		Boo::UIBMFontText* countText = dynamic_cast<Boo::UIBMFontText*>(textNode->getComponent("UIBMFontText"));
		if (countText) {
			countText->setColor(textColor);
			countText->setText(config->name + "x" + std::to_string(_m_data.rewards[i].count));
		}
	}

	if (_m_data.id == 7) {
		_layoutSpecialRewards(count);
	} else {
		_layoutNormalRewards(count);
	}
}

void PopupSignInItem::_layoutNormalRewards(int count)
{
	if (count == 0) return;

	// 图标行最多占136宽；增加奖励时缩短间距，允许重叠，保持图标大小不变。
	const float iconStep = count <= 2 ? 52.0f : (136.0f - kRewardIconSize) / (count - 1);
	const int fontSize = count <= 2 ? 30 : 18;
	for (int i = 0; i < count; ++i) {
		Boo::Node2D* iconNode = _m_rewardIcons[i];
		Boo::Node2D* textNode = _m_rewardTexts[i];
		if (!iconNode || !textNode) continue;

		iconNode->setPosition((i - (count - 1) / 2.0f) * iconStep, -5.0f, 0.0f);
		// 一到两项文字纵向居中；三到四项使用两列，避免挤出普通格底边。
		const float textX = count <= 2 ? 0.0f : (i % 2 == 0 ? -35.0f : 35.0f);
		const float textY = count == 1 ? -60.0f
			: count == 2 ? -48.0f - i * 26.0f : -48.0f - (i / 2) * 25.0f;
		textNode->setPosition(textX, textY, 0.0f);
		Boo::UIBMFontText* text = dynamic_cast<Boo::UIBMFontText*>(textNode->getComponent("UIBMFontText"));
		if (text) {
			text->setSize(fontSize);
			text->setLineHeight(fontSize);
		}
	}
}
void PopupSignInItem::_layoutSpecialRewards(int count)
{
	if (count == 0) return;

	// 右侧奖励区[-74,238]，与左侧日期留出间隔，各列图标和文字对齐。
	const float columnWidth = 312.0f / count;
	const int fontSize = count <= 2 ? 28 : count == 3 ? 20 : 16;
	for (int i = 0; i < count; ++i) {
		Boo::Node2D* iconNode = _m_rewardIcons[i];
		Boo::Node2D* textNode = _m_rewardTexts[i];
		if (!iconNode || !textNode) continue;

		const float x = 82.0f + (i - (count - 1) / 2.0f) * columnWidth;
		iconNode->setPosition(x, 7.0f, 0.0f);
		textNode->setPosition(x, -44.0f, 0.0f);
		Boo::UIBMFontText* text = dynamic_cast<Boo::UIBMFontText*>(textNode->getComponent("UIBMFontText"));
		if (text) {
			text->setSize(fontSize);
			text->setLineHeight(fontSize);
		}
	}
}
