#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "popup-signin.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include "core/components/ui/ui-input-event-intercept.h"
#include "core/asset/json-asset.h"
#include "../../../global/global-data.h"

// panel尺寸保持原设计，底板统一使用popup-panel-0.png并由bg节点适配。
static const float kPanelWidth = 652.0f;
static const float kPanelHeight = 793.0f;

// 签到奖励配置(JSON字面量，仅签到弹窗使用)：key=天数1~7，值为当天奖励数组(可配多项)
// 奖励id约定：1=金币 2=体力 3=经验 1002/1003=角色1002/1003碎片


PopupSignIn::PopupSignIn(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_ndMask(nullptr)
	, _m_ndPanel(nullptr)
	, _m_ndBg(nullptr)
	, _m_ndContent(nullptr)
	, _m_ndTitleBar(nullptr)
	, _m_ndTitle(nullptr)
	, _m_ndClose(nullptr)
	, _m_isAnimating(false)
	, _m_isHiding(false)
	, _m_animTime(0.0f)
	, _m_animDuration(0.15f)
	, _m_animFromScale(0.5f)
	, _m_animToScale(1.0f)
{
	// 签到奖励读取 XLSX 导出配置；state 在 show 时按已存进度刷新。
	for (int day = 1; day <= 7; day++) {
		PopupSignInItemData data;
		data.id = day;
        for(const auto& reward:GlobalConfig::getSignInRewards(day)) {
            PopupSignInRewardData item;item.itemId=reward.id;item.count=reward.num;data.rewards.push_back(item);
        }
		_m_signins.push_back(data);
	}
}

PopupSignIn::~PopupSignIn() {}

// 设置领取回调，奖励由 GlobalData 事务入账，主页仅展示。
void PopupSignIn::setOnRewardsGranted(std::function<void(const std::vector<RewardItem>&)> callback)
{
	_m_onRewardsGranted = callback;
}

void PopupSignIn::OnAwake()
{
	_createMask();
	_createPanel();
	// 不播动画，首次show时弹出
}

void PopupSignIn::OnEnable() {}

void PopupSignIn::Update(float deltaTime)
{
	_updatePanelAnim(deltaTime);
}

void PopupSignIn::LateUpdate(float deltaTime) {}

void PopupSignIn::OnDisable() {}

void PopupSignIn::OnDestroy()
{
}

void PopupSignIn::show()
{
	// 按GameData签到进度刷新各天状态后下发所有签到格
	_refreshSigninStates();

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

void PopupSignIn::hide()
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

void PopupSignIn::_createMask()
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
// 面板创建(含bg/标题栏/关闭按钮；内容待定)
// =========================================================================

void PopupSignIn::_createPanel()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// panel是面板本体：尺寸=底板尺寸(缩放动画以面板中心对称)
	_m_ndPanel = new Boo::Node2D("panel");
	node->addChild(_m_ndPanel);
	_m_ndPanel->setPosition(0.0f, -10.5f, 0.0f);
	_m_ndPanel->setSize(kPanelWidth, kPanelHeight);
	_m_ndPanel->setAnchor(0.5f, 0.5f);
	_m_ndPanel->setScale(0.5f, 0.5f, 0.5f); // 初始0.5，show时弹出

	// 点击面板区域不触发后面的事件
	_m_ndPanel->addComponent("UIInputEventIntercept");

	// bg：panel第一个子节点，统一卷轴底板，尺寸与panel一样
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

	// TitleBar：panel第二个子节点(@(0,0)，子节点直接用panel局部坐标)
	_m_ndTitleBar = new Boo::Node2D("TitleBar");
	_m_ndPanel->addChild(_m_ndTitleBar);
	_m_ndTitleBar->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndTitleBar->setSize(kPanelWidth, kPanelHeight);
	_m_ndTitleBar->setAnchor(0.5f, 0.5f);

	// TitleBar内bg：统一标题细线
	Boo::Node2D* titleBarBg = new Boo::Node2D("bg");
	_m_ndTitleBar->addChild(titleBarBg);
	titleBarBg->setPosition(0.0f, 268.5f, 0.0f);
	titleBarBg->setSize(532.0f, 2.0f);
	titleBarBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite* titleBarSprite = dynamic_cast<Boo::UISprite*>(titleBarBg->addComponent("UISprite"));
	if (titleBarSprite) {
		// titleBarSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(titleBarSprite, "images/home/popup-title-line-0.png", true);
	}

	// Title：标题文字"签到"(fs83,#282820)
	_m_ndTitle = new Boo::Node2D("Title");
	_m_ndTitleBar->addChild(_m_ndTitle);
	_m_ndTitle->setPosition(0.0f, 299.0f, 0.0f);
	_m_ndTitle->setSize(240.0f, 100.0f);
	_m_ndTitle->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* titleText = dynamic_cast<Boo::UIBMFontText*>(_m_ndTitle->addComponent("UIBMFontText"));
	if (titleText) {
		// titleText->setMaterial("shader/ui.mtl");
		titleText->setBMFont("fonts/ink.fnt");
		titleText->setSize(76);
		titleText->setLineHeight(76);
		titleText->setColor(TextColors::Normal);
		titleText->setText("签到");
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

	// 2行3列普通格(152x180,列x=-175/0/175对称等距,行y=132.5/-66整体上移8)
	// + 第7日特殊格(502x139@(0,-249)，左右边缘-251~251与3列行对齐)
	const float colX[3] = {-175.0f, 0.0f, 175.0f};
	const float rowY[2] = {132.5f, -66.0f};
	const char* rowTex[2] = {"images/home/home-atlas.atlas#popup-signin-item-r1.png", "images/home/home-atlas.atlas#popup-signin-item-r1.png"};
	for (int row = 0; row < 2; row++) {
		for (int col = 0; col < 3; col++) {
			_createItemNode(colX[col], rowY[row], rowTex[row]); // 内部已挂树并覆盖纹理
		}
	}
	_createSpecialItemNode(0.0f, -249.0f, "images/home/popup-signin-item7.png"); // 内部已挂树
}

// 创建普通签到格(152x180)并挂PopupSignInItem组件，创建后父级覆盖底图为行底图
Boo::Node2D* PopupSignIn::_createItemNode(float x, float y, const std::string& texture)
{
	Boo::Node2D* itemNode = new Boo::Node2D("SignInItem");
	itemNode->setPosition(x, y, 0.0f);
	itemNode->setSize(152.0f, 180.0f);
	itemNode->setAnchor(0.5f, 0.5f);

	PopupSignInItem* item = dynamic_cast<PopupSignInItem*>(itemNode->addComponent("PopupSignInItem"));
	if (item) {
		_m_items.push_back(item);
	}

	// 关键时序：addComponent时节点未挂树，组件OnAwake不会执行(引擎仅对树上节点同步Awake)，
	// 此时getComponent("UISprite")为null。必须先addChild触发OnAwake创建UISprite，再覆盖行底图
	_m_ndContent->addChild(itemNode);
	Boo::UISprite* itemSprite = dynamic_cast<Boo::UISprite*>(itemNode->getComponent("UISprite"));
	if (itemSprite) {
		SpriteResource::apply(itemSprite, texture, true); // 行底图非预载，异步加载
	}
	return itemNode;
}

// 创建第7日特殊格(502x139，左右边缘与3列行对齐)并挂PopupSignInItem组件
Boo::Node2D* PopupSignIn::_createSpecialItemNode(float x, float y, const std::string& texture)
{
	Boo::Node2D* itemNode = new Boo::Node2D("SignInItem7");
	itemNode->setPosition(x, y, 0.0f);
	itemNode->setSize(502.0f, 139.0f);
	itemNode->setAnchor(0.5f, 0.5f);

	PopupSignInItem* item = dynamic_cast<PopupSignInItem*>(itemNode->addComponent("PopupSignInItem"));
	if (item) {
		_m_items.push_back(item);
	}

	// 同普通格：先addChild触发组件OnAwake，再覆盖为第7日大格底图(米色底+棕色细描边)
	_m_ndContent->addChild(itemNode);
	Boo::UISprite* itemSprite = dynamic_cast<Boo::UISprite*>(itemNode->getComponent("UISprite"));
	if (itemSprite) {
		SpriteResource::apply(itemSprite, texture, true); // 第7日大格底图非预载，异步加载
	}
	return itemNode;
}

// 按GameData签到进度刷新各天状态并下发所有签到格：
//   状态：signinDay>=8=一轮领完全部已领；day<signinDay=已领(黑遮罩)；
//         day==signinDay且跨天可领=今日可签(可点击)；其余=未到
//   今日焦点(绿底highlight)：跨天可领=signinDay天(今天要领的)；今天已领=signinDay-1天(最近领取的)；
//                           一轮领完=第7天
void PopupSignIn::_refreshSigninStates()
{
	bool claimable = GlobalData::isSigninClaimable();
	int focusDay = 0;
	if (GlobalData::signinDay >= 8) {
		focusDay = 7;
	} else if (claimable) {
		focusDay = GlobalData::signinDay;
	} else if (GlobalData::signinDay > 1) {
		focusDay = GlobalData::signinDay - 1;
	}

	for (auto& signin : _m_signins) {
		signin.highlight = (signin.id == focusDay);
		if (GlobalData::signinDay >= 8) {
			signin.state = ESignInState::Claimed;
		} else if (signin.id < GlobalData::signinDay) {
			signin.state = ESignInState::Claimed;
		} else if (signin.id == GlobalData::signinDay && claimable) {
			signin.state = ESignInState::Claimable;
		} else {
			signin.state = ESignInState::Locked;
		}
	}
	_refreshItems();
}

// 刷新所有签到格(数据+签到回调)
void PopupSignIn::_refreshItems()
{
	for (size_t i = 0; i < _m_items.size(); i++) {
		if (i < _m_signins.size()) {
			_m_items[i]->setData(_m_signins[i], [this](int day) {
				_onSignInClaimed(day);
			});
		}
	}
}

// 签到领取：更新签到进度/时间并写缓存，发放奖励后刷新签到格
void PopupSignIn::_onSignInClaimed(int day) {
    const auto rewards=GlobalData::claimSignIn(day);
    if(rewards.empty()) return;
    if(_m_onRewardsGranted) _m_onRewardsGranted(rewards); // 已入账，仅展示。
    _refreshSigninStates();
}


// =========================================================================
// panel动画：show 当前->1.0，hide 当前->0.5(结束后隐藏节点)
// =========================================================================

void PopupSignIn::_updatePanelAnim(float deltaTime)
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
