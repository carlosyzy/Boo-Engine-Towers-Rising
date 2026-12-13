#include "../../global/text-colors.h"
#include "../../core/sprite-resource.h"
#include "home-map.h"
#include "home-map-ambient.h"
#include "../../global/global-data.h"
#include "../../global/global-config.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/asset/json-asset.h"
#include "core/input/input.h"
#include "ui/effect-upgrade-hint.h"
#include "core/components/ui/ui-button.h"
#include "../../global/global-event.h"
#include "../../core/components/ui-frame-animation.h"
#include <vector>
#include <cmath>
#include <algorithm>

namespace {
constexpr float kCoinGainDuration = 1.6f;
constexpr float kCoinGainRise = 60.0f;
constexpr float kCoinGainOffsetY = 40.0f;
}


HomeMap::HomeMap(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_ndWillow(nullptr)
	, _m_ndWallB(nullptr)
	, _m_ndAppleTree(nullptr)
	, _m_ndWalnut(nullptr)
	, _m_ndFarm(nullptr)
	, _m_ndMain(nullptr)
	, _m_ndBamboo(nullptr)
	, _m_ndKitchen(nullptr)
	, _m_ndWallF(nullptr)
	, _m_ndWarriorCamp(nullptr)
	, _m_ndArcherCamp(nullptr)
	, _m_ndHomePlate(nullptr)
	, _m_ndWillowPlate(nullptr)
	, _m_ndAppleTreePlate(nullptr)
	, _m_ndWalnutPlate(nullptr)
	, _m_ndBambooPlate(nullptr)
	, _m_ndFarmPlate(nullptr)
	, _m_ndKitchenPlate(nullptr)
	, _m_ndHomeUpgrade(nullptr)
	, _m_ndWillowUpgrade(nullptr)
	, _m_ndAppleTreeUpgrade(nullptr)
	, _m_ndWalnutUpgrade(nullptr)
	, _m_ndBambooUpgrade(nullptr)
	, _m_ndFarmUpgrade(nullptr)
	, _m_ndKitchenUpgrade(nullptr)
	, _m_ndWarriorCampUpgrade(nullptr)
	, _m_ndArcherCampUpgrade(nullptr)
	, _m_ndHomeCoin(nullptr)
	, _m_ndWillowCoin(nullptr)
	, _m_ndAppleTreeCoin(nullptr)
	, _m_ndWalnutCoin(nullptr)
	, _m_ndBambooCoin(nullptr)
	, _m_ndFarmCoin(nullptr)
	, _m_ndKitchenCoin(nullptr)
	, _m_coinTimer(0.0f)
	, _m_coinBobTime(0.0f)
	, _m_homeLevel(-1)
	, _m_ndElements(nullptr)
	, _m_willowLevel(-1)
	, _m_appleTreeLevel(-1)
	, _m_walnutLevel(-1)
	, _m_mainLevel(-1)
	, _m_bambooLevel(-1)
	, _m_farmLevel(-1)
	, _m_kitchenLevel(-1)
	, _m_warriorCampLevel(-1)
	, _m_archerCampLevel(-1)
	, _m_isDragging(false)
	, _m_touchStartX(0.0f)
	, _m_touchStartY(0.0f)
	, _m_mapStartX(0.0f)
	, _m_mapStartY(0.0f)
	, _m_dragMinX(-400.0f)
	, _m_dragMaxX(400.0f)
	, _m_dragLimitY(200.0f)
	, _m_touchStartId(0)
	, _m_touchMoveId(0)
	, _m_touchEndId(0)
	
{
}

HomeMap::~HomeMap() {}

void HomeMap::OnAwake()
{
	_createBackground();
	// 地面动物先于建筑创建，确保建筑始终遮挡公鸡。
	auto* animals = new Boo::Node2D("Animals");
	getNode()->addChild(animals);
	_createMaps();
	_createPlates();
	_createUpgrades();
	_createCoins();
	// 直接使用缓存等级，避免先加载零级建筑再被HomeUI替换。
	setHomeLevel(GlobalData::getElementLevel("Home"));
	setBambooUnlocked();
	setFarmUnlocked();
	setKitchenUnlocked();
	setWillowUnlocked();
	setAppleTreeUnlocked();
	setWalnutUnlocked();
	setBambooLevel(GlobalData::getElementLevel("Bamboo"));
	setFarmLevel(GlobalData::getElementLevel("Farm"));
	setKitchenLevel(GlobalData::getElementLevel("Kitchen"));
	setWillowLevel(GlobalData::getElementLevel("Willow"));
	setAppleTreeLevel(GlobalData::getElementLevel("AppleTree"));
	setWalnutLevel(GlobalData::getElementLevel("Walnut"));
	setWarriorCampLevel(GlobalData::getElementLevel("WarriorCamp"));
	setArcherCampLevel(GlobalData::getElementLevel("ArcherCamp"));
	// 金币气泡初始刷新(可见性与数字)
	refreshCoins();

	auto* ambient = new Boo::Node2D("Ambient");
	ambient->setSize(1600, 1600);
	getNode()->addChild(ambient);
	ambient->addComponent("HomeMapAmbient");
}

void HomeMap::OnEnable()
{
	_registerTouchEvents();
}

void HomeMap::Update(float deltaTime)
{
	_updateCoinGains(deltaTime);
	// 金币气泡：每1秒经refreshCoins统一刷新一次可领数量与显示
	// (可领数由本地缓存时间戳与当前时间差计算，退出游戏期间同样累积)
	_m_coinTimer += deltaTime;
	if (_m_coinTimer >= 1.0f) {
		_m_coinTimer = 0.0f;
		refreshCoins();
	}
	// 气泡内容整体轻微上下浮动(各元素相位错开)
	_m_coinBobTime += deltaTime;
	int index = 0;
	for (const std::string& name : GlobalData::getOutputElementNames()) {
		Boo::Node2D* coin = _getCoinNode(name);
		++index;
		if (!coin || !coin->getActive()) continue;
		Boo::Node2D* bubble = dynamic_cast<Boo::Node2D*>(coin->getChildByName("ndBubble"));
		if (!bubble) continue;
		const float phase = _m_coinBobTime * 2.0f + index * 1.3f;
		bubble->setPosition(0.0f, std::sin(phase) * 3.0f, 0.0f);
	}
}

void HomeMap::LateUpdate(float deltaTime) {}

void HomeMap::OnDisable()
{
	_unregisterTouchEvents();
}

void HomeMap::OnDestroy()
{
	_m_coinGains.clear();
}

// =========================================================================
// 背景创建
// =========================================================================

void HomeMap::_createBackground()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// bg：纯色底(默认图染色244,230,205)，铺满2000x2000
	Boo::Node2D* ndBg = new Boo::Node2D("bg");
	ndBg->setPosition(0.0f, 0.0f, 0.0f);
	ndBg->setSize(2000.0f, 2000.0f);
	ndBg->setAnchor(0.5f, 0.5f);
	node->addChild(ndBg);
	Boo::UISprite* bgSprite = dynamic_cast<Boo::UISprite*>(ndBg->addComponent("UISprite"));
	if (bgSprite) {
		// bgSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(bgSprite, Boo::AssetBuiltinTexture::Default);
		bgSprite->setColor(236.0f / 255.0f, 220.0f / 255.0f, 196.0f / 255.0f, 1.0f);
	}

	// bgImage：背景图(原图1254x1254拉伸显示)
	Boo::Node2D* ndBgImage = new Boo::Node2D("bgImage");
	ndBgImage->setPosition(0.0f, 0.0f, 0.0f);
	ndBgImage->setSize(1600.0f, 1600.0f);
	ndBgImage->setAnchor(0.5f, 0.5f);
	node->addChild(ndBgImage);
	Boo::UISprite* bgImageSprite = dynamic_cast<Boo::UISprite*>(ndBgImage->addComponent("UISprite"));
	if (bgImageSprite) {
		// bgImageSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(bgImageSprite, "images/home/bg.png");
	}
}

// =========================================================================
// 地图元素节点创建(按layout.json children顺序)
// =========================================================================

void HomeMap::_createMaps()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// 元素容器父节点：所有建筑/铭牌/升级图标挂它下面，整体上移70
	_m_ndElements = new Boo::Node2D("ndElements");
	_m_ndElements->setPosition(0.0f, 70.0f, 0.0f);
	_m_ndElements->setSize(2000.0f, 2000.0f);
	_m_ndElements->setAnchor(0.5f, 0.5f);
	node->addChild(_m_ndElements);

	// 顺序严格按 layout.json children
	// 默认全部上锁,由 setHomeLevel 按解锁配置显示

	_m_ndWallB = new Boo::Node2D("ndWallB");
	_m_ndWallB->addComponent("UISprite");
	_m_ndElements->addChild(_m_ndWallB);

	_m_ndAppleTree = new Boo::Node2D("ndAppleTree");
	_m_ndAppleTree->addComponent("UISprite");
	_m_ndAppleTree->setActive(false);
	_m_ndElements->addChild(_m_ndAppleTree);

	_m_ndWalnut = new Boo::Node2D("ndWalnut");
	_m_ndWalnut->addComponent("UISprite");
	_m_ndWalnut->setActive(false);
	_m_ndElements->addChild(_m_ndWalnut);

	_m_ndFarm = new Boo::Node2D("ndFarm");
	_m_ndFarm->addComponent("UISprite");
	_m_ndFarm->setActive(false);
	_m_ndElements->addChild(_m_ndFarm);

	_m_ndMain = new Boo::Node2D("ndMain");
	_m_ndMain->addComponent("UISprite");
	_m_ndElements->addChild(_m_ndMain);

	_m_ndBamboo = new Boo::Node2D("ndBamboo");
	_m_ndBamboo->addComponent("UISprite");
	_m_ndBamboo->setActive(false);
	_m_ndElements->addChild(_m_ndBamboo);

	_m_ndKitchen = new Boo::Node2D("ndKitchen");
	_m_ndKitchen->addComponent("UISprite");
	_m_ndKitchen->setActive(false);
	_m_ndElements->addChild(_m_ndKitchen);

	_m_ndWallF = new Boo::Node2D("ndWallF");
	_m_ndWallF->addComponent("UISprite");
	_m_ndElements->addChild(_m_ndWallF);

	// 柳树层级较高：显示在前墙前方(盖住前墙)，仅兵营在其上
	_m_ndWillow = new Boo::Node2D("ndWillow");
	_m_ndWillow->addComponent("UISprite");
	_m_ndWillow->setActive(false);
	_m_ndElements->addChild(_m_ndWillow);

	_m_ndWarriorCamp = new Boo::Node2D("ndWarriorCamp");
	_m_ndWarriorCamp->addComponent("UISprite");
	_m_ndWarriorCamp->setActive(false);
	_m_ndElements->addChild(_m_ndWarriorCamp);

	_m_ndArcherCamp = new Boo::Node2D("ndArcherCamp");
	_m_ndArcherCamp->addComponent("UISprite");
	_m_ndArcherCamp->setActive(false);
	_m_ndElements->addChild(_m_ndArcherCamp);
}

// =========================================================================
// 铭牌节点统一创建
// =========================================================================

void HomeMap::_createPlates()
{
	// 所有元素都有铭牌(统一底图BtnBuild.png + 竖排中文名动态显示)
	_m_ndWillowPlate = _createPlate("Willow", "柳树");
	_m_ndAppleTreePlate = _createPlate("AppleTree", "苹果树");
	_m_ndWalnutPlate = _createPlate("Walnut", "核桃树");
	_m_ndHomePlate = _createPlate("Home", "宅院");
	_m_ndBambooPlate = _createPlate("Bamboo", "竹林");
	_m_ndFarmPlate = _createPlate("Farm", "农场");
	_m_ndKitchenPlate = _createPlate("Kitchen", "厨房");
}

// =========================================================================
// 升级图标节点统一创建
// =========================================================================

void HomeMap::_createUpgrades()
{
	// 所有元素都创建升级图标
	_m_ndWillowUpgrade = _createUpgrade();
	_m_ndAppleTreeUpgrade = _createUpgrade();
	_m_ndWalnutUpgrade = _createUpgrade();
	_m_ndHomeUpgrade = _createUpgrade();
	_m_ndBambooUpgrade = _createUpgrade();
	_m_ndFarmUpgrade = _createUpgrade();
	_m_ndKitchenUpgrade = _createUpgrade();
    refreshUpgradeHints();
}

void HomeMap::refreshUpgradeHints()
{
    const std::pair<const char*,Boo::Node2D*> hints[] = {
        {"Home",_m_ndHomeUpgrade},{"Farm",_m_ndFarmUpgrade},{"Bamboo",_m_ndBambooUpgrade},
        {"Kitchen",_m_ndKitchenUpgrade},{"Willow",_m_ndWillowUpgrade},
        {"AppleTree",_m_ndAppleTreeUpgrade},{"Walnut",_m_ndWalnutUpgrade}
    };
    for(const auto& [name,node]:hints) {
        if(!node) continue;
        int cost=-1;
        if(GlobalData::canUpgradeElement(name)) {
            const int level=GlobalData::getElementLevel(name);
            if(std::string(name)=="Home") {
                if(const auto* c=GlobalConfig::getHomeConfig(level)) cost=c->upgradeGold;
            } else if(const auto* c=GlobalConfig::getHomeElementConfig(name,level)) cost=c->upgradeGold;
        }
        node->setActive(cost>=0 && GlobalData::getPlayerGold()>=cost);
    }
    setWarriorCampUpgradeVisible(false);
    setArcherCampUpgradeVisible(false);
}

// =========================================================================
// 铭牌节点创建
// =========================================================================

Boo::Node2D* HomeMap::_createPlate(const std::string& name, const std::string& title)
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return nullptr;
	Boo::Node2D* plate = new Boo::Node2D("ndPlate"+name);
	_m_ndElements->addChild(plate);
	plate->setSize(33, 110);
	Boo::UISprite* sprite = dynamic_cast<Boo::UISprite*>(plate->addComponent("UISprite"));
	if (sprite) {
		// sprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(sprite, "images/home/home-atlas.atlas#BtnBuild.png", true);
		//SpriteResource::apply(sprite, "images/home/home-atlas.atlas#BtnBuild.png");
	}
	// 名字文字(竖排, ink字库黑色), 整体上移10:
	// 2字: 18号 y[+23,+1]  3字: 15号 y[+28,+11,-6]
	std::vector<std::string> titleChars; // UTF-8拆字
	for (size_t i = 0; i < title.size();) {
		unsigned char c = static_cast<unsigned char>(title[i]);
		int len = (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : (c >= 0xC0) ? 2 : 1;
		titleChars.push_back(title.substr(i, len));
		i += len;
	}
	int nameFontSize = 25;
	std::vector<float> nameYs;
	if (titleChars.size() == 2) {
		nameYs = {23.0f, 1.0f};
	} else if (titleChars.size() == 3) {
		nameFontSize = 21;
		nameYs = {28.0f, 11.0f, -6.0f};
	} else {
		nameYs = {0.0f};
	}
	for (size_t i = 0; i < nameYs.size() && i < titleChars.size(); i++) {
		Boo::Node2D* charNode = new Boo::Node2D("ndNameText");
		charNode->setPosition(0.0f, nameYs[i], 0.0f);
		charNode->setSize(20.0f, 20.0f);
		charNode->setAnchor(0.5f, 0.5f);
		plate->addChild(charNode);
		charNode->addComponent("UIBMFontText");
		Boo::UIBMFontText* charText = dynamic_cast<Boo::UIBMFontText*>(charNode->getComponent("UIBMFontText"));
		if (charText) {
			// charText->setMaterial("shader/ui.mtl");
			charText->setBMFont("fonts/ink.fnt");
			charText->setSize(nameFontSize);
			charText->setLineHeight(nameFontSize);
			charText->setColor(TextColors::Normal);
			charText->setText(titleChars[i]);
		}
	}

	// 添加等级文本节点(随名字整体上移10)
	Boo::Node2D* textNode = new Boo::Node2D("ndLevelText");
	plate->addChild(textNode);
	textNode->setPosition(0, -20, 0);
	textNode->addComponent("UIBMFontText");
	Boo::UIBMFontText* bmfont = dynamic_cast<Boo::UIBMFontText*>(textNode->getComponent("UIBMFontText"));
	if (bmfont) {
		// bmfont->setMaterial("shader/ui.mtl");
		bmfont->setBMFont("fonts/ink.fnt");
		bmfont->setText("Lv.1");
		bmfont->setSize(nameFontSize);
		bmfont->setLineHeight(nameFontSize);  // 与名字文字同字号(2字名25/3字名21)
		bmfont->setColor(TextColors::Positive);  // 深红色
	}
	textNode->setAnchor(0.5f, 0.5f);

	// 添加按钮组件，点击时发送铭牌点击事件
	plate->addComponent("UIButton");
	Boo::UIButton* button = dynamic_cast<Boo::UIButton*>(plate->getComponent("UIButton"));
	button->setType(Boo::EUIButtonType::Scale);
	if (button) {
		button->setOnClickListener([name](Boo::FNodeTouchEvent& event) {
			Boo::audioManager->playSound("audios/button.mp3");
			Boo::event->emit(Boo::GameEvent_HomePlateClick, name);
		});
	}

	plate->setActive(false);
	return plate;
}

// =========================================================================
// 升级图标节点创建（地图子节点，与铭牌同级，位置在铭牌右上角）
// =========================================================================

Boo::Node2D* HomeMap::_createUpgrade()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return nullptr;

	Boo::Node2D* upgrade = new Boo::Node2D("ndUpgrade");
	upgrade->setActive(false); // 创建时先隐藏，规则检查通过后才显示。
	_m_ndElements->addChild(upgrade);
	upgrade->setSize(37, 55);

	// 升级箭头提示组件：内部创建子节点显示图片，并上下往返移动
	upgrade->addComponent("EffectUpgradeHint");

	return upgrade;
}

// =========================================================================
// 金币气泡节点统一创建(可领金币>0时显示，点击领取)
// =========================================================================

void HomeMap::_createCoins()
{
	// 所有产出型建筑都有金币气泡
	_m_ndHomeCoin = _createCoin("Home");
	_m_ndWillowCoin = _createCoin("Willow");
	_m_ndAppleTreeCoin = _createCoin("AppleTree");
	_m_ndWalnutCoin = _createCoin("Walnut");
	_m_ndBambooCoin = _createCoin("Bamboo");
	_m_ndFarmCoin = _createCoin("Farm");
	_m_ndKitchenCoin = _createCoin("Kitchen");
}

Boo::Node2D* HomeMap::_createCoin(const std::string& name)
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return nullptr;

	// 气泡节点(触摸目标)：位置由_updateCoinPosition按元素等级同步到元素顶部
	Boo::Node2D* coin = new Boo::Node2D("ndCoin" + name);
	_m_ndElements->addChild(coin);
	coin->setSize(66, 41);
	coin->setAnchor(0.5f, 0.5f);
	coin->setActive(false);

	// 气泡内容(浮动动画整体作用于该节点)
	Boo::Node2D* bubble = new Boo::Node2D("ndBubble");
	coin->addChild(bubble);
	bubble->setPosition(0.0f, 0.0f, 0.0f);
	bubble->setSize(66, 41);
	bubble->setAnchor(0.5f, 0.5f);

	// 气泡底图(圆角矩形+下指尾巴)
	Boo::UISprite* bgSprite = dynamic_cast<Boo::UISprite*>(bubble->addComponent("UISprite"));
	if (bgSprite) {
		// bgSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(bgSprite, "images/home/home-atlas.atlas#coin-bubble.png", true);
	}

	// 金币图标(气泡内左侧，向右2px；y+5对齐气泡主体垂直中心)
	Boo::Node2D* icon = new Boo::Node2D("ndIcon");
	bubble->addChild(icon);
	icon->setPosition(-14.0f, 5.0f, 0.0f);
	icon->setSize(24, 24);
	icon->setAnchor(0.5f, 0.5f);
	Boo::UISprite* iconSprite = dynamic_cast<Boo::UISprite*>(icon->addComponent("UISprite"));
	if (iconSprite) {
		// iconSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(iconSprite, "images/icons/icons-atlas.atlas#icon-gold.png", true);
	}

	// 数量文本(ink字库，纯数字，气泡内 icon 已示意金币)
	Boo::Node2D* textNode = new Boo::Node2D("ndCountText");
	bubble->addChild(textNode);
	textNode->setPosition(12.0f, 4.0f, 0.0f);
	textNode->setSize(40, 34);
	textNode->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* countText = dynamic_cast<Boo::UIBMFontText*>(textNode->addComponent("UIBMFontText"));
	if (countText) {
		// countText->setMaterial("shader/ui.mtl");
		countText->setBMFont("fonts/ink.fnt");
		countText->setSize(38);
		countText->setLineHeight(38);
		countText->setColor(TextColors::Normal);
		countText->setText("0");
	}

	// 点击领取：发送金币气泡点击事件(由HomeUI领取入账并刷新)
	coin->addComponent("UIButton");
	Boo::UIButton* button = dynamic_cast<Boo::UIButton*>(coin->getComponent("UIButton"));
	button->setType(Boo::EUIButtonType::Scale);
	if (button) {
		button->setOnClickListener([name](Boo::FNodeTouchEvent& event) {
			Boo::audioManager->playSound("audios/button.mp3");
			Boo::event->emit(Boo::GameEvent_HomeCoinClick, name);
		});
	}

	return coin;
}

Boo::Node2D* HomeMap::_getCoinNode(const std::string& name)
{
	if (name == "Home") return _m_ndHomeCoin;
	if (name == "Willow") return _m_ndWillowCoin;
	if (name == "AppleTree") return _m_ndAppleTreeCoin;
	if (name == "Walnut") return _m_ndWalnutCoin;
	if (name == "Bamboo") return _m_ndBambooCoin;
	if (name == "Farm") return _m_ndFarmCoin;
	if (name == "Kitchen") return _m_ndKitchenCoin;
	return nullptr;
}

// 气泡中心相对元素中心的y偏移(元素等级0~7，按贴图非透明顶部+气泡高度换算；
// 建筑随等级增高，气泡位置随之抬高)
float HomeMap::_coinBubbleOffset(const std::string& name, int level)
{
	static const std::unordered_map<std::string, std::vector<float>> kOffsets = {
		{"Home",      {78.0f, 82.0f, 86.0f, 90.0f, 94.0f, 98.0f, 102.0f, 106.0f, 110.0f, 114.0f, 118.0f, 122.0f}},
		{"AppleTree", {20.0f, 39.0f, 54.0f, 59.0f, 68.0f, 71.0f, 71.0f, 71.0f}},
		{"Walnut",    {24.0f, 43.0f, 53.0f, 74.0f, 75.0f, 70.0f, 73.0f, 73.0f}},
		{"Farm",      {39.0f, 49.0f, 62.0f, 64.0f, 64.0f, 64.0f, 64.0f, 64.0f}},
		{"Bamboo",    {18.0f, 51.0f, 56.0f, 65.0f, 86.0f, 86.0f, 86.0f, 86.0f}},
		{"Kitchen",   {64.0f, 72.0f, 71.0f, 66.0f, 69.0f, 77.0f, 75.0f, 74.0f}},
		{"Willow",    {28.0f, 48.0f, 50.0f, 59.0f, 77.0f, 77.0f, 77.0f, 77.0f}},
	};
	const auto it = kOffsets.find(name);
	if (it == kOffsets.end() || it->second.empty()) return 0.0f;
	int index = level;
	if (index < 0) index = 0;
	if (index >= (int)it->second.size()) index = (int)it->second.size() - 1;
	return it->second[index];
}

// 气泡位置同步：元素节点当前位置 + 按元素等级查表的顶部偏移
void HomeMap::_updateCoinPosition(const std::string& name)
{
	Boo::Node2D* coin = _getCoinNode(name);
	Boo::Node2D* element = getElementNode(name);
	if (!coin || !element) return;
	const Boo::Vec3& pos = element->getPosition();
	const float offsetY = _coinBubbleOffset(name, GlobalData::getElementLevel(name));
	coin->setPosition(pos.getX(), pos.getY() + offsetY, 0.0f);
}

// 刷新金币气泡：可领>0显示并更新数字，否则隐藏
void HomeMap::refreshCoins()
{
	for (const std::string& name : GlobalData::getOutputElementNames()) {
		Boo::Node2D* coin = _getCoinNode(name);
		if (!coin) continue;
		const int count = GlobalData::getOutputCoin(name);
		auto& gain = _m_coinGains[name];
		const int increase = count - gain.count;
		gain.count = count;
		if (increase > 0) _showCoinGain(name, increase);
		coin->setActive(count > 0);
		if (count <= 0) continue;
		Boo::Node2D* bubble = dynamic_cast<Boo::Node2D*>(coin->getChildByName("ndBubble"));
		if (!bubble) continue;
		Boo::Node2D* textNode = dynamic_cast<Boo::Node2D*>(bubble->getChildByName("ndCountText"));
		if (!textNode) continue;
		Boo::UIBMFontText* countText = dynamic_cast<Boo::UIBMFontText*>(textNode->getComponent("UIBMFontText"));
		if (countText) countText->setText(std::to_string(count));
	}
}

// 产出提示挂在元素容器下，随地图拖动，与可点击气泡互相独立。
void HomeMap::_showCoinGain(const std::string& name, int amount)
{
	auto& gain = _m_coinGains[name];
	if (!gain.node) {
		gain.node = new Boo::Node2D("ndCoinGain" + name);
		gain.node->setSize(66, 41);
		_m_ndElements->addChild(gain.node);

		auto* icon = new Boo::Node2D("Icon");
		icon->setSize(24, 24);
		icon->setPosition(-14, 5, 0);
		gain.node->addChild(icon);
		gain.icon = dynamic_cast<Boo::UISprite*>(icon->addComponent("UISprite"));
		// gain.icon->setMaterial("shader/ui.mtl");
		gain.icon->setSizeMode(Boo::ESizeMode::Custom);
		SpriteResource::apply(gain.icon, "images/icons/icons-atlas.atlas#icon-gold.png", true);

		auto* text = new Boo::Node2D("Count");
		text->setSize(40, 34);
		text->setPosition(12, 4, 0);
		gain.node->addChild(text);
		gain.text = dynamic_cast<Boo::UIBMFontText*>(text->addComponent("UIBMFontText"));
		// gain.text->setMaterial("shader/ui.mtl");
		gain.text->setBMFont("fonts/ink.fnt");
		gain.text->setSize(38);
		gain.text->setLineHeight(38);
	}
	gain.elapsed = 0.0f;
	gain.text->setText("+" + std::to_string(amount));
	gain.text->setColor(TextColors::PositiveR, TextColors::PositiveG, TextColors::PositiveB, 1.0f);
	gain.icon->setColor(1, 1, 1, 1);
	gain.node->setActive(true);
	_updateCoinGains(0.0f);
}

void HomeMap::_updateCoinGains(float deltaTime)
{
	for (auto& [name, gain] : _m_coinGains) {
		if (!gain.node || !gain.node->getActive()) continue;
		gain.elapsed += deltaTime;
		if (gain.elapsed >= kCoinGainDuration) {
			gain.node->setActive(false);
			continue;
		}
		auto* coin = _getCoinNode(name);
		if (!coin) continue;
		const auto& pos = coin->getPosition();
		const float t = gain.elapsed / kCoinGainDuration;
		gain.node->setPosition(pos.getX(), pos.getY() + kCoinGainOffsetY + kCoinGainRise * t, 0);
		// 前半段清晰显示，后半段逐渐淡出。
		const float alpha = std::min(1.0f, (1.0f - t) * 2.0f);
		gain.icon->setColor(1, 1, 1, alpha);
		gain.text->setColor(TextColors::PositiveR, TextColors::PositiveG, TextColors::PositiveB, alpha);
	}
}

// =========================================================================
// 家园等级设置
// =========================================================================

void HomeMap::setHomeLevel(int level)
{
	if (level < 0 || level == _m_homeLevel) return;
	_m_homeLevel = level;
	_setHomeLayout(level);
	_updateCoinPosition("Home");
}

void HomeMap::_setHomeLayout(int level) {
	
	// 布局统一读 home-layout.json(不再按住宅等级区分)
	Boo::Asset* asset = Boo::assetManager->loadAsset("configs/home-layout.json");
	Boo::JsonAsset* jsonAsset = dynamic_cast<Boo::JsonAsset*>(asset);
	if (!jsonAsset) return;
	json root = jsonAsset->getJson();
	if (root.is_null()) return;
	json& children = root["children"];
	if (children.is_array()) {
		for (int i = 0; i < children.size(); i++) {
			json& child = children[i];
			std::string name = child["name"].get<std::string>();
			float x = child["x"].get<float>();
			float y = child["y"].get<float>();
			float width = child["width"].get<float>();
			float height = child["height"].get<float>();
			if (width <= 0 || height <= 0) continue;

			if (name == "WallB") {
				_setLayoutTransfrom(_m_ndWallB, x, y, width, height);
				_setTexture(_m_ndWallB, "WallB", level);
				_m_ndWallB->setActive(true);
			}
			else if (name == "WallF") {
				_setLayoutTransfrom(_m_ndWallF, x, y, width, height);
				_setTexture(_m_ndWallF, "WallF", level);
				_m_ndWallF->setActive(true);
			}
			else if (name == "Main") {
				_setLayoutTransfrom(_m_ndMain, x, y, width, height);
				_setPlateTransfrom(_m_ndHomePlate, x+40, y - height / 4);
				_setUpgradeTransfrom(_m_ndHomeUpgrade, x+ 50, y - height / 4+80);
				_setTexture(_m_ndMain, "Main", level);
				_m_ndMain->setActive(true);
				_m_ndHomePlate->setActive(true);
				_updatePlateLevelText(_m_ndHomePlate, level);
			}
			else if (name == "Willow") {
				_setLayoutTransfrom(_m_ndWillow, x, y, width, height);
				_setPlateTransfrom(_m_ndWillowPlate, x, y - 65);
				_setUpgradeTransfrom(_m_ndWillowUpgrade, x + 10, y +10);
				_updateCoinPosition("Willow");
			}
			else if (name == "AppleTree") {
				_setLayoutTransfrom(_m_ndAppleTree, x, y, width, height);
				_setPlateTransfrom(_m_ndAppleTreePlate, x, y - 65);
				_setUpgradeTransfrom(_m_ndAppleTreeUpgrade, x + 10, y +10);
				_updateCoinPosition("AppleTree");
			}
			else if (name == "Walnut") {
				_setLayoutTransfrom(_m_ndWalnut, x, y, width, height);
				_setPlateTransfrom(_m_ndWalnutPlate, x, y - 65);
				_setUpgradeTransfrom(_m_ndWalnutUpgrade, x + 10, y +10);
				_updateCoinPosition("Walnut");
			}
			else if (name == "Farm") {
				_setLayoutTransfrom(_m_ndFarm, x, y, width, height);
				_setPlateTransfrom(_m_ndFarmPlate, x, y - 65);
				_setUpgradeTransfrom(_m_ndFarmUpgrade, x + 10, y +10);
				_updateCoinPosition("Farm");
			}
			else if (name == "Bamboo") {
				_setLayoutTransfrom(_m_ndBamboo, x, y, width, height);
				_setPlateTransfrom(_m_ndBambooPlate, x, y - 65);
				_setUpgradeTransfrom(_m_ndBambooUpgrade, x + 10, y +10);
				_updateCoinPosition("Bamboo");
			}
			else if (name == "Kitchen") {
				_setLayoutTransfrom(_m_ndKitchen, x, y, width, height);
				_setPlateTransfrom(_m_ndKitchenPlate, x, y - 65);
				_setUpgradeTransfrom(_m_ndKitchenUpgrade, x + 10, y +10);
				_updateCoinPosition("Kitchen");
			}
			
			else if (name == "WarriorCamp") {
				_setLayoutTransfrom(_m_ndWarriorCamp, x, y, width, height);
			}
			else if (name == "ArcherCamp") {
				_setLayoutTransfrom(_m_ndArcherCamp, x, y, width, height);
			}
		}
	}
}

void HomeMap::_setLayoutTransfrom(Boo::Node2D* node, float x, float y, float width, float height) {
	node->setPosition(x, y, 0);
	node->setSize(width, height);
	node->setAnchor(0.5f, 0.5f);
}

void HomeMap::_setPlateTransfrom(Boo::Node2D* node, float x, float y) {
	if (node==nullptr) return;
	node->setPosition(x, y - 25.0f, 0); // 铭牌整体下移25(15+10)
	node->setAnchor(0.5f, 0.5f);
}

// 升级图标位置：铭牌右上角（铭牌尺寸30x100，anchor(1,1)右上角对齐）
void HomeMap::_setUpgradeTransfrom(Boo::Node2D* node, float x, float y) {
	if (!node) return;
	node->setPosition(x + 15.0f, y - 50.0f, 0.0f);
}

void HomeMap::_updatePlateLevelText(Boo::Node2D* plate, int level) {
	if (!plate) return;
	Boo::Node2D* textNode = dynamic_cast<Boo::Node2D*>(plate->getChildByName("ndLevelText"));
	if (!textNode) return;
	Boo::UIBMFontText* bmfont = dynamic_cast<Boo::UIBMFontText*>(textNode->getComponent("UIBMFontText"));
	if (!bmfont) return;
	// 格式：Lv.(等级+1)
	std::string text = "Lv." + std::to_string(level + 1);
	bmfont->setText(text);
}

void HomeMap::_registerTouchEvents() {
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// 触摸开始：记录起始坐标（用 worldX/worldY 屏幕坐标，不随节点移动变化）
	_m_touchStartId = Boo::input->onNodeTouchStart(node, [this](Boo::FNodeTouchEvent& event) {
		_m_isDragging = true;
		_m_touchStartX = event.worldX;
		_m_touchStartY = event.worldY;
		const Boo::Vec3& pos = dynamic_cast<Boo::Node2D*>(getNode())->getPosition();
		_m_mapStartX = pos.getX();
		_m_mapStartY = pos.getY();
	},this, true);

	// 触摸移动：按偏移量移动地图（限制范围）
	_m_touchMoveId = Boo::input->onNodeTouchMove(node, [this](Boo::FNodeTouchEvent& event) {
		if (!_m_isDragging) return;
		Boo::Node2D* mapNode = dynamic_cast<Boo::Node2D*>(getNode());
		if (!mapNode) return;

		float offsetX = event.worldX - _m_touchStartX;
		float offsetY = event.worldY - _m_touchStartY;

		// 计算目标位置并限制范围(X轴: [-500,50]，Y轴: ±200)
		float targetX = _m_mapStartX + offsetX;
		float targetY = _m_mapStartY + offsetY;

		if (targetX > _m_dragMaxX) targetX = _m_dragMaxX;
		if (targetX < _m_dragMinX) targetX = _m_dragMinX;
		if (targetY > _m_dragLimitY) targetY = _m_dragLimitY;
		if (targetY < -_m_dragLimitY) targetY = -_m_dragLimitY;

		mapNode->setPosition(targetX, targetY, 0);
	},this, true);

	// 触摸结束：结束拖拽
	_m_touchEndId = Boo::input->onNodeTouchEnd(node, [this](Boo::FNodeTouchEvent& event) {
		_m_isDragging = false;
	},this, true);
}

void HomeMap::_unregisterTouchEvents() {
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	if (_m_touchStartId != 0) {
		Boo::input->offNodeTouch(node, _m_touchStartId);
		_m_touchStartId = 0;
	}
	if (_m_touchMoveId != 0) {
		Boo::input->offNodeTouch(node, _m_touchMoveId);
		_m_touchMoveId = 0;
	}
	if (_m_touchEndId != 0) {
		Boo::input->offNodeTouch(node, _m_touchEndId);
		_m_touchEndId = 0;
	}
	_m_isDragging = false;
}

// =========================================================================
// 各元素解锁状态设置
// =========================================================================

void HomeMap::setWillowUnlocked() {
	_m_ndWillow->setActive(true);
	_m_ndWillowPlate->setActive(true);
}
void HomeMap::setAppleTreeUnlocked() {
	_m_ndAppleTree->setActive(true);
	_m_ndAppleTreePlate->setActive(true);
}
void HomeMap::setWalnutUnlocked() {
	_m_ndWalnut->setActive(true);
	_m_ndWalnutPlate->setActive(true);
}
void HomeMap::setBambooUnlocked() {
	_m_ndBamboo->setActive(true);
	_m_ndBambooPlate->setActive(true);
}
void HomeMap::setFarmUnlocked() {
	_m_ndFarm->setActive(true);
	_m_ndFarmPlate->setActive(true);
}
void HomeMap::setKitchenUnlocked() {
	_m_ndKitchen->setActive(true);
	_m_ndKitchenPlate->setActive(true);
}
void HomeMap::setWarriorCampUnlocked() {
	_m_ndWarriorCamp->setActive(true);
}
void HomeMap::setArcherCampUnlocked() {
	_m_ndArcherCamp->setActive(true);
}

// =========================================================================
// 各元素等级设置
// =========================================================================

void HomeMap::setWillowLevel(int level)
{
	if (level < 0 || level == _m_willowLevel) return;
	_m_willowLevel = level;
	_setTexture(_m_ndWillow, "Willow", level);
	_updatePlateLevelText(_m_ndWillowPlate, level);
	_updateCoinPosition("Willow");
}

void HomeMap::setAppleTreeLevel(int level)
{
	if (level < 0 || level == _m_appleTreeLevel) return;
	_m_appleTreeLevel = level;
	_setTexture(_m_ndAppleTree, "AppleTree", level);
	_updatePlateLevelText(_m_ndAppleTreePlate, level);
	_updateCoinPosition("AppleTree");
}

void HomeMap::setWalnutLevel(int level)
{
	if (level < 0 || level == _m_walnutLevel) return;
	_m_walnutLevel = level;
	_setTexture(_m_ndWalnut, "Walnut", level);
	_updatePlateLevelText(_m_ndWalnutPlate, level);
	_updateCoinPosition("Walnut");
}
void HomeMap::setBambooLevel(int level)
{
	if (level < 0 || level == _m_bambooLevel) return;
	_m_bambooLevel = level;
	_setTexture(_m_ndBamboo, "Bamboo", level);
	_updatePlateLevelText(_m_ndBambooPlate, level);
	_updateCoinPosition("Bamboo");
}

void HomeMap::setFarmLevel(int level)
{
	if (level < 0 || level == _m_farmLevel) return;
	_m_farmLevel = level;
	_setTexture(_m_ndFarm, "Farm", level);
	_updatePlateLevelText(_m_ndFarmPlate, level);
	_updateCoinPosition("Farm");
}

void HomeMap::setKitchenLevel(int level)
{
	if (level < 0 || level == _m_kitchenLevel) return;
	_m_kitchenLevel = level;
	_setTexture(_m_ndKitchen, "Kitchen", level);
	_updatePlateLevelText(_m_ndKitchenPlate, level);
	_updateCoinPosition("Kitchen");
}

void HomeMap::setWarriorCampLevel(int level)
{
	if (_m_ndWarriorCamp) _m_ndWarriorCamp->setActive(level >= 0);
	if (level == _m_warriorCampLevel) return;
	_m_warriorCampLevel = level;
	if (level >= 0) _setTexture(_m_ndWarriorCamp, "WarriorCamp", level);
}

void HomeMap::setArcherCampLevel(int level)
{
	if (_m_ndArcherCamp) _m_ndArcherCamp->setActive(level >= 0);
	if (level == _m_archerCampLevel) return;
	_m_archerCampLevel = level;
	if (level >= 0) _setTexture(_m_ndArcherCamp, "ArcherCamp", level);
}

void HomeMap::_setTexture(Boo::Node2D* node, const std::string& elementName, int level)
{
	if (!node) return;
	std::string texturePath = "images/element/" + elementName + std::to_string(level) + ".png";
	Boo::UISprite* sprite = dynamic_cast<Boo::UISprite*>(node->getComponent("UISprite"));
	if (sprite) {
		// sprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(sprite, texturePath, true);
	}
}

// =========================================================================
// 元素节点获取
// =========================================================================

Boo::Node2D* HomeMap::getElementNode(const std::string& name)
{
	if (name == "Home") return _m_ndMain;
	if (name == "Willow") return _m_ndWillow;
	if (name == "AppleTree") return _m_ndAppleTree;
	if (name == "Walnut") return _m_ndWalnut;
	if (name == "Farm") return _m_ndFarm;
	if (name == "Bamboo") return _m_ndBamboo;
	if (name == "Kitchen") return _m_ndKitchen;
	if (name == "WarriorCamp") return _m_ndWarriorCamp;
	if (name == "ArcherCamp") return _m_ndArcherCamp;
	return nullptr;
}

void HomeMap::playUpgradeEffect(const std::string& name, std::function<void()> middleCall)
{
	Boo::Node2D* elementNode = getElementNode(name);
	if (!elementNode) {
		LOGW("[TowersRising:HomeMap]::element [%s] node not found, skip upgrade effect", name.c_str());
		return;
	}

	Boo::Node2D* mapNode = dynamic_cast<Boo::Node2D*>(getNode());
	if (!mapNode) return;
	const Boo::Vec3& pos = elementNode->getPosition();
	const Boo::Size& elementSize = elementNode->getSize();

	// 特效节点挂在元素容器父节点下，位置同步元素节点(元素本地坐标即容器内坐标)
	Boo::Node2D* effect = new Boo::Node2D("EffectUpgradeAnim");
	effect->setAnchor(0.5f, 0.5f);

	effect->setPosition(pos.getX(), pos.getY(), pos.getZ());
	_m_ndElements->addChild(effect);

	// 帧动画组件要求节点先添加UISprite
	Boo::UISprite* sprite = dynamic_cast<Boo::UISprite*>(effect->addComponent("UISprite"));
	if (sprite){
		// sprite->setMaterial("shader/ui.mtl");
		// Raw模式：节点自动使用图片的原始大小
		sprite->setSizeMode(Boo::ESizeMode::Custom);
		effect->setSize(elementSize.getWidth(), elementSize.getWidth());
	}

	UIFrameAnimation* anim = dynamic_cast<UIFrameAnimation*>(effect->addComponent("UIFrameAnimation"));
	if (anim) {
		anim->setMidCallback(middleCall);
		std::vector<std::string> frames;
		for (int i = 0; i < 27; i++) {
			frames.push_back(std::to_string(i) + ".png");
		}
		anim->playAsync(0.02f, "images/effect/ef-element-upgrade/ef-element-upgrade-atlas.atlas", frames);
	}
}

// =========================================================================
// 升级图标显示控制
// =========================================================================

void HomeMap::setHomeUpgradeVisible(bool visible)
{
	if (_m_ndHomeUpgrade) _m_ndHomeUpgrade->setActive(visible);
}

void HomeMap::setWillowUpgradeVisible(bool visible)
{
	if (_m_ndWillowUpgrade) _m_ndWillowUpgrade->setActive(visible);
}

void HomeMap::setAppleTreeUpgradeVisible(bool visible)
{
	if (_m_ndAppleTreeUpgrade) _m_ndAppleTreeUpgrade->setActive(visible);
}

void HomeMap::setWalnutUpgradeVisible(bool visible)
{
	if (_m_ndWalnutUpgrade) _m_ndWalnutUpgrade->setActive(visible);
}

void HomeMap::setBambooUpgradeVisible(bool visible)
{
	if (_m_ndBambooUpgrade) _m_ndBambooUpgrade->setActive(visible);
}

void HomeMap::setFarmUpgradeVisible(bool visible)
{
	if (_m_ndFarmUpgrade) _m_ndFarmUpgrade->setActive(visible);
}

void HomeMap::setKitchenUpgradeVisible(bool visible)
{
	if (_m_ndKitchenUpgrade) _m_ndKitchenUpgrade->setActive(visible);
}

void HomeMap::setWarriorCampUpgradeVisible(bool visible)
{
	if (_m_ndWarriorCampUpgrade) _m_ndWarriorCampUpgrade->setActive(visible);
}

void HomeMap::setArcherCampUpgradeVisible(bool visible)
{
	if (_m_ndArcherCampUpgrade) _m_ndArcherCampUpgrade->setActive(visible);
}
