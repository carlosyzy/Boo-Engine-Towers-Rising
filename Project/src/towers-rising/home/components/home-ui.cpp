#include "../../core/avatar-frame.h"
#include "../../global/text-colors.h"
#include "home-ui.h"
#include "../../core/sprite-resource.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/font/bmfont-manager.h"
#include "core/util/fmt-util.h"
#include "core/components/ui/ui-slider.h"
#include "core/components/ui/ui-button.h"
#include "home-map.h"
#include "ui/popup-element-msg.h"
#include "ui/popup-element-upgrade.h"
#include "ui/popup-notice.h"
#include "ui/popup-setting.h"
#include "ui/popup-user-info.h"
#include "ui/popup-role.h"
#include "ui/popup-task.h"
#include "ui/popup-signin.h"
#include "ui/popup-weapon.h"
#include "ui/popup-title.h"
#include "ui/effect-upgrade-power.h"
#include "ui/effect-upgrade-user.h"
#include "../../common/ui/ui-toast.h"
#include "../../common/ui/ui-popup-reward.h"
#include <algorithm>
#include <utility>
#include <cmath>
#include "../../global/global-event.h"
#include "../../global/global-data.h"
#include "../../global/global-config.h"
#include "../home-entity.h"
#include "../../game/game-entity.h"
#include "../../towers-rising.h"

// 布局"当前战力:数值"组合(BMFont文本以节点位置为中心水平渲染，节点anchor不参与文字绘制)：
// 按两段文本实测宽度拼接(标签右缘与数值左缘间隔6px)，整体以x=0为中心
static void _layoutPowerDisplay(Boo::Node2D* labelNode, Boo::Node2D* valueNode)
{
    auto* labelText = dynamic_cast<Boo::UIBMFontText*>(labelNode ? labelNode->getComponent("UIBMFontText") : nullptr);
    auto* valueText = dynamic_cast<Boo::UIBMFontText*>(valueNode ? valueNode->getComponent("UIBMFontText") : nullptr);
    if (!labelText || !valueText) return;
    float labelWidth = 0.0f;
    float textHeight = 0.0f;
    float valueWidth = 0.0f;
    Boo::BMFontManager* fontManager = Boo::BMFontManager::getInstance();
    if (labelText->getBMFont()) {
        fontManager->getTextSize(Boo::FmtUtil::utf8_to_wstring("当前战力:"), 50, 50, labelText->getBMFont(), labelWidth, textHeight);
    }
    if (valueText->getBMFont()) {
        fontManager->getTextSize(valueText->getText(), 50, 50, valueText->getBMFont(), valueWidth, textHeight);
    }
    const float gap = 6.0f;
    const float left = -(labelWidth + gap + valueWidth) / 2.0f;
    labelNode->setPosition(left + labelWidth / 2.0f, 0.0f, 0.0f);
    valueNode->setPosition(left + labelWidth + gap + valueWidth / 2.0f, 0.0f, 0.0f);
}

// 保留本次运行最后展示的局外战力，回到主页时也能提示结算造成的变化。
static int lastDisplayedHomePower = -1;

HomeUI::HomeUI(std::string name, Boo::Node* node, std::string uuid)
    : Boo::Component(name, node, uuid)
    , _m_plateClickEventId(0)
    , _m_coinClickEventId(0)
    , _m_userUpgrading(false)
    , _m_ndBtnChallenge(nullptr)
    , _m_ndExpBar(nullptr)
    , _m_ndExpPercent(nullptr)
    , _m_ndGoldValue(nullptr)
    , _m_ndStaminaValue(nullptr)
    , _m_ndPowerDisplayValue(nullptr)
    , _m_ndSigninReddot(nullptr)
    , _m_ndTaskReddot(nullptr)
    , _m_effectPower(nullptr)
    , _m_popupNotice(nullptr)
    , _m_popupSetting(nullptr)
    , _m_popupUserInfo(nullptr)
    , _m_popupRole(nullptr)
    , _m_popupTask(nullptr)
    , _m_popupSignIn(nullptr)
    , _m_popupWeapon(nullptr)
    , _m_popupTitle(nullptr)
    , _m_popupElementMsg(nullptr)
    , _m_popupElementUpgrade(nullptr)
    , _m_toast(nullptr) {}

HomeUI::~HomeUI() {}

void HomeUI::OnAwake()
{
    // 注册到HomeEntity，供其他地方调用
    HomeEntity::homeUI = this;
    // 按长期装备刷新主页预览；本局修正随 GamePlayer 销毁。
    GlobalData::refreshBonusRecords();
    _createUILayers();
    _createUIElements();
    _m_lastCombatPower = lastDisplayedHomePower >= 0
        ? lastDisplayedHomePower : GlobalData::getFinalCombatPower();
    _refreshPowerDisplay();
    // 本局奖励已在结算界面展示；每次进入主页独立检查升级。
    GameEntity::clearResult();
    _tryPlayerLevelUp();
    // 根据全局数据初始化地图元素等级
    _refreshMapLevels();
    // 根据玩家金币刷新升级图标显示
    _refreshMapUpgrade();
    // 刷新签到入口红点(跨天可领显示)
    _refreshSigninReddot();
    // 刷新任务入口红点(有可领取任务时显示)
    _refreshTaskReddot();
}

void HomeUI::OnEnable()
{
    // 监听铭牌点击事件
    _m_plateClickEventId = Boo::event->on(Boo::GameEvent_HomePlateClick, [this](std::string name) {
        _onPlateClick(name);
    });
    // 监听金币气泡点击事件
    _m_coinClickEventId = Boo::event->on(Boo::GameEvent_HomeCoinClick, [this](std::string name) {
        _onCoinClick(name);
    });
}

void HomeUI::Update(float deltaTime)
{
    if (_m_lastCombatPower != GlobalData::getFinalCombatPower())
        _refreshPowerDisplay();
}

void HomeUI::LateUpdate(float deltaTime) {}

void HomeUI::OnDisable()
{
    if (_m_plateClickEventId != 0) {
        Boo::event->off(_m_plateClickEventId);
        _m_plateClickEventId = 0;
    }
    if (_m_coinClickEventId != 0) {
        Boo::event->off(_m_coinClickEventId);
        _m_coinClickEventId = 0;
    }
}

void HomeUI::OnDestroy()
{
    // 清除HomeEntity引用
    if (HomeEntity::homeUI == this) {
        HomeEntity::homeUI = nullptr;
    }
    // 清空待展示的升级队列(升级UI为子节点，随场景一起销毁)
    _m_pendingUserLevels.clear();
    _m_userUpgrading = false;
}

// =========================================================================
// 对局奖励结算
// =========================================================================

// 对局奖励结算：胜利时应用GameEntity奖励到GameData(战力/经验/金币)，
// 战力变化播放滚动特效，经验满足升级条件则逐级弹升级UI展示后刷新奖励，
// 结算完成后清空GameEntity结果，失败无奖励直接清空



// 经验满足当前等级升级所需则连续升级：
// 数据立即入账(扣经验/升级/奖励，保证GameData一致)，
// 每级记录战力变化前后值入展示队列，逐级弹升级UI，UI展示完毕后刷新该级奖励显示
void HomeUI::_tryPlayerLevelUp()
{
    const auto levels=GlobalData::collectLevelUps();
    for(const auto& pending:levels) _m_pendingUserLevels.push_back(pending);
    const bool leveled=!levels.empty();

    if (leveled) {
        // 升级奖励已入账，立即同步当前战力，包含装备/称号等永久加成。
        _refreshPowerDisplay();
        // 经验条按升级后剩余经验刷新
        _refreshExpProgress();
        // 逐级展示升级UI(展示中则由完成回调继续推进)
        if (!_m_userUpgrading) {
            _showNextUserUpgrade();
        }
    }
}

// 展示下一级升级UI：从队列取一级，创建全屏节点(事件拦截)+EffectUpgradeUser组件，
// 出现后即可点击关闭，关闭回调刷新显示并继续下一级；升级奖励直接在此面板内展示。
void HomeUI::_showNextUserUpgrade()
{
    if (_m_pendingUserLevels.empty()) {
        _m_userUpgrading = false;
        return;
    }
    _m_userUpgrading = true;

    UserUpgradePending pending = _m_pendingUserLevels.front();
    _m_pendingUserLevels.erase(_m_pendingUserLevels.begin());

    Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
    if (!node) {
        _m_userUpgrading = false;
        return;
    }

    Boo::Node2D* upNode = new Boo::Node2D("EffectUpgradeUser");
    upNode->setPosition(0.0f, 0.0f, 0.0f);
    upNode->setSize(720.0f, 1600.0f);
    upNode->setAnchor(0.5f, 0.5f);
    _m_ndTips->addChild(upNode);

    // 全屏事件拦截，阻止触摸穿透到底层
    upNode->addComponent("UIInputEventIntercept");

    EffectUpgradeUser* comp = dynamic_cast<EffectUpgradeUser*>(upNode->addComponent("EffectUpgradeUser"));
    if (comp) {
        // 内部等级从0起，展示从Lv.1起；pending.level是升级后的内部等级。
        comp->init(pending.level, pending.level + 1, pending.rewardGold,
            pending.powerAfter - pending.powerBefore, [this, pending]() {
            _onUserUpgradeShown(pending.level, pending.powerBefore, pending.powerAfter);
        });
    } else {
        _m_userUpgrading = false;
    }
}

// 单级升级UI展示完毕：刷新该级升级奖励显示(战力滚动特效/金币/战力/升级图标)，
// 若队列中还有待展示等级则继续下一级
void HomeUI::_onUserUpgradeShown(int level, int powerBefore, int powerAfter)
{
    LOGI("[TowersRising:HomeUI]::user upgrade ui done, level=%d", level);
    _refreshPowerDisplay();
    refreshGold();
    refreshStamina();
    _refreshMapUpgrade();
    _showNextUserUpgrade();
}

// 战力变化特效：调用预创建的EffectUpgradePower组件show显示，
// 播完(缩放+滚动+停留)组件自动隐藏节点，供下次复用；数值无变化不显示
void HomeUI::_showPowerEffect(int before, int after)
{
    if (before == after) return;
    if (_m_effectPower) {
        _m_effectPower->show(before, after);
    }
}

// 按玩家当前经验与升级所需经验刷新经验条进度(满级显示100%)
void HomeUI::_refreshExpProgress()
{
    if (auto* text = dynamic_cast<Boo::UIBMFontText*>(_m_ndLevelValue ? _m_ndLevelValue->getComponent("UIBMFontText") : nullptr)) {
        text->setText("Lv." + std::to_string(GlobalData::getPlayerLevel() + 1));
    }
    const UserConfig* user = GlobalConfig::getUserConfig(GlobalData::getPlayerLevel());
    if (!user || user->exp <= 0 || GlobalData::getPlayerLevel() >= GlobalConfig::getMaxUserLevel()) {
        refreshExpBar(1.0f); // 满级：经验条全满
        return;
    }
    refreshExpBar((float)GlobalData::getPlayerExp() / (float)user->exp);
}

// 固定层级在所有业务节点之前创建，后续懒创建不会改变层与层之间的顺序。
void HomeUI::_createUILayers()
{
    auto* node = dynamic_cast<Boo::Node2D*>(getNode());
    if (!node) return;
    const auto createLayer = [node](const char* name) {
        auto* layer = new Boo::Node2D(name);
        layer->setPosition(0.0f, 0.0f, 0.0f);
        layer->setSize(720.0f, 1600.0f);
        layer->setAnchor(0.5f, 0.5f);
        node->addChild(layer);
        return layer;
    };
    _m_ndUIRoot = createLayer("ui-root");
    _m_ndPopup = createLayer("popup");
    _m_ndTips = createLayer("tips");
    _m_ndToast = createLayer("toast");
    auto* toastNode = new Boo::Node2D("ui-toast");
    toastNode->setPosition(0.0f, 0.0f, 0.0f);
    toastNode->setSize(720.0f, 1600.0f);
    toastNode->setAnchor(0.5f, 0.5f);
    _m_ndToast->addChild(toastNode);
    _m_toast = dynamic_cast<UIToast*>(toastNode->addComponent("UIToast"));
}

void HomeUI::showTips(const std::string& text)
{
    if (_m_toast) _m_toast->showTips(text);
}

// 复用弹窗也移到popup层末尾；奖励展示期间始终保留在普通弹窗上方。
void HomeUI::_bringPopupToFront(Boo::Component* popup)
{
    if (!popup || !_m_ndPopup) return;
    auto& children = _m_ndPopup->getChildren();
    const auto moveToEnd = [&children](Boo::Node* node) {
        const auto it = std::find(children.begin(), children.end(), node);
        if (it != children.end()) std::rotate(it, it + 1, children.end());
    };
    moveToEnd(popup->getNode());
    if (_m_popupReward && _m_popupReward->isShowing()) {
        moveToEnd(_m_popupReward->getNode());
    }
}

void HomeUI::grantRewards(const std::vector<RewardItem>& rewards) {
    _showGrantedRewards(GlobalData::grantRewards(rewards));
}

void HomeUI::_showGrantedRewards(const std::vector<RewardItem>& rewards) {
    refreshGold();refreshStamina();_refreshExpProgress();_tryPlayerLevelUp();
    _refreshMapUpgrade();
    showReward(rewards);
}


void HomeUI::showReward(const std::vector<RewardItem>& rewards)
{
    if (std::none_of(rewards.begin(), rewards.end(), [](const RewardItem& item) { return item.id > 0 && item.num > 0; })) return;
    if (!_m_popupReward) {
        auto* popup = _createPopupNode("Reward");
        if (!popup) return;
        _m_popupReward = dynamic_cast<UIPopupReward*>(popup->addComponent("UIPopupReward"));
        if (!_m_popupReward) { popup->destroy(); return; }
        _m_popupReward->init([this]() { _onRewardClosed(); });
    }
    if (_m_popupReward->isShowing()) {
        _m_rewardQueue.push_back(rewards);
        return;
    }
    _m_popupReward->show(rewards);
}

void HomeUI::_onRewardClosed()
{
    if (_m_rewardQueue.empty()) return;
    auto rewards = std::move(_m_rewardQueue.front());
    _m_rewardQueue.pop_front();
    showReward(rewards);
}

// 创建弹窗根节点(720x1280全屏,居中,挂载弹窗组件)
Boo::Node2D* HomeUI::_createPopupNode(const std::string& name)
{
    Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
    if (!node || !_m_ndPopup) return nullptr;

    Boo::Node2D* popup = new Boo::Node2D(name);
    popup->setPosition(0.0f, 0.0f, 0.0f);
    popup->setSize(720.0f, 1280.0f);
    popup->setAnchor(0.5f, 0.5f);
    _m_ndPopup->addChild(popup);
    return popup;
}

// 显示元素信息弹窗(不存在则创建,存在直接show刷新内容)
void HomeUI::_showPopupElementMsg(const std::string& name)
{
    if (!_m_popupElementMsg) {
        Boo::Node2D* popup = _createPopupNode("PopupElementMsg");
        if (!popup) return;
        _m_popupElementMsg = dynamic_cast<PopupElementMsg*>(popup->addComponent("PopupElementMsg"));
    }
    if (_m_popupElementMsg) {
        // 通过元素名称获取：标题、当前等级、元素图片、描述
        int level = GlobalData::getElementLevel(name);
        std::string image = (name == "Home") ? "Main" : name; // 家园显示主屋图片
        _bringPopupToFront(_m_popupElementMsg);
        _m_popupElementMsg->show(_getElementTitle(name), level, image, _getElementDesc(name));
    }
}

// 元素名称对应标题
std::string HomeUI::_getElementTitle(const std::string& name)
{
    if (name == "Home") return "宅院";
    if (name == "Farm") return "农场";
    if (name == "Bamboo") return "竹林";
    if (name == "Kitchen") return "厨房";
    if (name == "Willow") return "柳树";
    if (name == "AppleTree") return "苹果树";
    if (name == "Walnut") return "核桃树";
    if (name == "WarriorCamp") return "战士营";
    if (name == "ArcherCamp") return "弓箭营地";
    return name;
}

// 元素名称对应描述
std::string HomeUI::_getElementDesc(const std::string& name)
{
    if (name == "Home") return "温馨的宅院，升级可以强化城墙与主屋，\n守护家园安全。";
    if (name == "Farm") return "生产粮食的农场，等级越高产量越丰，\n是家园发展的根基。";
    if (name == "Bamboo") return "郁郁葱葱的竹林，等级越高产量越丰。";
    if (name == "Kitchen") return "烹饪美食的厨房，等级越高产量越丰。";
    if (name == "Willow") return "随风摇曳的柳树，等级越高产量越丰。";
    if (name == "AppleTree") return "硕果累累的苹果树，等级越高产量越丰。";
    if (name == "Walnut") return "核桃树，产出坚硬的核桃，等级越高产量越丰。";
    if (name == "WarriorCamp") return "训练战士的营地，提升战士的战斗力。";
    if (name == "ArcherCamp") return "弓箭手的训练场，提升弓箭手的射术。";
    return "";
}

// 获取HomeMap组件（ndMap与ndUI同级，通过父节点查找）
HomeMap* HomeUI::_getHomeMap()
{
    Boo::Node2D* uiNode = dynamic_cast<Boo::Node2D*>(getNode());
    if (!uiNode) return nullptr;

    Boo::Node2D* root = dynamic_cast<Boo::Node2D*>(uiNode->getParent());
    if (!root) return nullptr;
    Boo::Node2D* mapNode = dynamic_cast<Boo::Node2D*>(root->getChildByName("ndMap"));
    if (!mapNode) return nullptr;
    return dynamic_cast<HomeMap*>(mapNode->getComponent("HomeMap"));
}

// 根据GameData中的等级，调用HomeMap的设置函数
void HomeUI::_refreshMapLevels()
{
    HomeMap* map = _getHomeMap();
    if (!map) return;

    map->setHomeLevel(GlobalData::getElementLevel("Home"));
    // 元素等级(-1表示未解锁，不设置)
    if (GlobalData::getElementLevel("Farm") >= 0) map->setFarmLevel(GlobalData::getElementLevel("Farm"));
    if (GlobalData::getElementLevel("Bamboo") >= 0) map->setBambooLevel(GlobalData::getElementLevel("Bamboo"));
    if (GlobalData::getElementLevel("Kitchen") >= 0) map->setKitchenLevel(GlobalData::getElementLevel("Kitchen"));
    if (GlobalData::getElementLevel("Willow") >= 0) map->setWillowLevel(GlobalData::getElementLevel("Willow"));
    if (GlobalData::getElementLevel("AppleTree") >= 0) map->setAppleTreeLevel(GlobalData::getElementLevel("AppleTree"));
    if (GlobalData::getElementLevel("Walnut") >= 0) map->setWalnutLevel(GlobalData::getElementLevel("Walnut"));
    map->setWarriorCampLevel(GlobalData::getElementLevel("WarriorCamp"));
    map->setArcherCampLevel(GlobalData::getElementLevel("ArcherCamp"));
}

// 铭牌点击分流：满足升级规则且金币足够弹出升级弹窗，否则弹出详情弹窗
void HomeUI::_onPlateClick(const std::string& name)
{
    int cost = _getElementUpgradeCost(name);
    if (cost >= 0 && GlobalData::getPlayerGold() >= cost) {
        _showPopupElementUpgrade(name, cost);
    } else {
        _showPopupElementMsg(name);
    }
}

// 金币气泡点击：领取产出金币入账，刷新金币显示与升级图标并立即刷新气泡
void HomeUI::_onCoinClick(const std::string& name)
{
    const int coin = GlobalData::claimOutputCoin(name);
    if (coin <= 0) return;
    GlobalData::setPlayerGold(GlobalData::getPlayerGold() + coin);
    refreshGold();
    _refreshMapUpgrade();
    showReward({{static_cast<int>(EBaseRewardId::Gold), coin}});
    if (HomeMap* map = _getHomeMap()) map->refreshCoins();
}

// 获取元素当前等级的升级消耗金币(不满足升级规则/无配置/未解锁返回-1)
int HomeUI::_getElementUpgradeCost(const std::string& name)
{
    // 先按升级规则门控：满级或条件不满足时视为不可升级
    if (name == "Home") {
        if (!_isHomeUpgradeable()) return -1;
        const HomeConfig* config = GlobalConfig::getHomeConfig(GlobalData::getElementLevel("Home"));
        return config ? config->upgradeGold : -1;
    }
    if (!_isElementUpgradeable(name)) return -1;
    if (name == "Farm") {
        const HomeElementConfig* config = GlobalConfig::getFarmConfig(GlobalData::getElementLevel("Farm"));
        return config ? config->upgradeGold : -1;
    }
    if (name == "Bamboo") {
        const HomeElementConfig* config = GlobalConfig::getBambooConfig(GlobalData::getElementLevel("Bamboo"));
        return config ? config->upgradeGold : -1;
    }
    if (name == "Kitchen") {
        const HomeElementConfig* config = GlobalConfig::getKitchenConfig(GlobalData::getElementLevel("Kitchen"));
        return config ? config->upgradeGold : -1;
    }
    if (name == "Willow") {
        const HomeElementConfig* config = GlobalConfig::getWillowConfig(GlobalData::getElementLevel("Willow"));
        return config ? config->upgradeGold : -1;
    }
    if (name == "AppleTree") {
        const HomeElementConfig* config = GlobalConfig::getAppleTreeConfig(GlobalData::getElementLevel("AppleTree"));
        return config ? config->upgradeGold : -1;
    }
    if (name == "Walnut") {
        const HomeElementConfig* config = GlobalConfig::getWalnutConfig(GlobalData::getElementLevel("Walnut"));
        return config ? config->upgradeGold : -1;
    }
    // 战士营/弓箭营地：暂无升级配置
    return -1;
}

// 宅院是否可升级：未满级 + 玩家显示等级达到Home表门槛
bool HomeUI::_isHomeUpgradeable() {return GlobalData::canUpgradeElement("Home");}


// 元素是否可升级：未解锁/已满级不可；升级需满足建筑表require_home_level
bool HomeUI::_isElementUpgradeable(const std::string& name) {return GlobalData::canUpgradeElement(name);}


// 显示元素升级弹窗(不存在则创建,存在直接show刷新内容)
void HomeUI::_showPopupElementUpgrade(const std::string& name, int cost)
{
    if (!_m_popupElementUpgrade) {
        Boo::Node2D* popup = _createPopupNode("PopupElementUpgrade");
        if (!popup) return;
        _m_popupElementUpgrade = dynamic_cast<PopupElementUpgrade*>(popup->addComponent("PopupElementUpgrade"));
    }
    if (_m_popupElementUpgrade) {
        int level = GlobalData::getElementLevel(name);
        _bringPopupToFront(_m_popupElementUpgrade);
        _m_popupElementUpgrade->show("升级", name, level, cost);
    }
}

// 显示公告弹窗(不存在则创建,存在直接show刷新内容)
void HomeUI::_showPopupNotice()
{
    if (!_m_popupNotice) {
        Boo::Node2D* popup = _createPopupNode("PopupNotice");
        if (!popup) return;
        _m_popupNotice = dynamic_cast<PopupNotice*>(popup->addComponent("PopupNotice"));
    }
    if (_m_popupNotice) {
        _bringPopupToFront(_m_popupNotice);
        _m_popupNotice->show("公告", "守护家园，开始挑战！\n每日挑战可获得经验与金币。");
    }
}

// 显示设置弹窗(不存在则创建,存在直接show)
void HomeUI::_showPopupSetting()
{
    if (!_m_popupSetting) {
        Boo::Node2D* popup = _createPopupNode("PopupSetting");
        if (!popup) return;
        _m_popupSetting = dynamic_cast<PopupSetting*>(popup->addComponent("PopupSetting"));
    }
    if (_m_popupSetting) {
        _bringPopupToFront(_m_popupSetting);
        _m_popupSetting->show();
    }
}

// 显示玩家个人信息弹窗(不存在则创建,存在直接show刷新数据)
void HomeUI::_showPopupUserInfo()
{
    if (!_m_popupUserInfo) {
        Boo::Node2D* popup = _createPopupNode("PopupUserInfo");
        if (!popup) return;
        _m_popupUserInfo = dynamic_cast<PopupUserInfo*>(popup->addComponent("PopupUserInfo"));
        if (_m_popupUserInfo) {
            // 点击头像打开称号弹窗
            _m_popupUserInfo->setOnTitleClick([this]() {
                _showPopupTitle();
            });
        }
    }
    if (_m_popupUserInfo) {
        _bringPopupToFront(_m_popupUserInfo);
        _m_popupUserInfo->show();
    }
}

// 显示角色弹窗(不存在则创建,存在直接show刷新加成数值与动画)
void HomeUI::_showPopupRole()
{
    if (!_m_popupRole) {
        Boo::Node2D* popup = _createPopupNode("PopupRole");
        if (!popup) return;
        _m_popupRole = dynamic_cast<PopupRole*>(popup->addComponent("PopupRole"));
        if (_m_popupRole) {
            // 使用角色后刷新顶部头像，并按新角色刷新加成记录与战力显示；
            // 总战力变化(角色加成)时播放战力提示特效
            _m_popupRole->setOnRoleUsed([this](int roleId) {
                _refreshAvatar();
                GlobalData::refreshBonusRecords();
                _refreshPowerDisplay();
            });
            // 解锁金币不足等提示接toast显示
            _m_popupRole->setOnToast([this](const std::string& msg) {
                showTips(msg);
            });
            // 解锁成功扣除了金币，刷新顶部金币显示
            _m_popupRole->setOnRoleUnlocked([this](int roleId) {
                refreshGold();
            });
        }
    }
    if (_m_popupRole) {
        _bringPopupToFront(_m_popupRole);
        _m_popupRole->show();
    }
}

// 刷新顶部用户信息区头像(按当前绑定角色读Player表icon字段)
void HomeUI::_refreshAvatar()
{
    Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
    if (!node) return;

    // ui-root -> UI -> UerInfo -> UserInofAvatar -> avatar
    Boo::Node2D* uiNode = dynamic_cast<Boo::Node2D*>(_m_ndUIRoot->getChildByName("UI"));
    Boo::Node2D* userInfoNode = dynamic_cast<Boo::Node2D*>(uiNode ? uiNode->getChildByName("UerInfo") : nullptr);
    Boo::Node2D* avatarNode = dynamic_cast<Boo::Node2D*>(userInfoNode ? userInfoNode->getChildByName("UserInofAvatar") : nullptr);
    Boo::Node2D* avatarImageNode = dynamic_cast<Boo::Node2D*>(avatarNode ? avatarNode->getChildByName("avatar") : nullptr);
    Boo::UISprite* avatarSprite = dynamic_cast<Boo::UISprite*>(avatarImageNode ? avatarImageNode->getComponent("UISprite") : nullptr);
    if (avatarSprite) {
        const CombatPlayerConfig* roleConfig = GlobalConfig::getCombatPlayerConfig(GlobalData::playerRoleId);
        if (roleConfig && !roleConfig->icon.empty()) {
            SpriteResource::apply(avatarSprite, roleConfig->icon); // icons图集已在启动时预载
        } else {
            avatarSprite->setTexture(Boo::AssetBuiltinTexture::Default);
        }
    }
}

// 刷新顶部用户信息区头像边框(按当前称号读Title表borderRes字段)
void HomeUI::_refreshTitleBorder()
{
    Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
    if (!node) return;

    // ui-root -> UI -> UerInfo -> UserInofAvatar -> border
    Boo::Node2D* uiNode = dynamic_cast<Boo::Node2D*>(_m_ndUIRoot->getChildByName("UI"));
    Boo::Node2D* userInfoNode = dynamic_cast<Boo::Node2D*>(uiNode ? uiNode->getChildByName("UerInfo") : nullptr);
    Boo::Node2D* avatarNode = dynamic_cast<Boo::Node2D*>(userInfoNode ? userInfoNode->getChildByName("UserInofAvatar") : nullptr);
    Boo::Node2D* borderNode = dynamic_cast<Boo::Node2D*>(avatarNode ? avatarNode->getChildByName("border") : nullptr);
    Boo::UISprite* borderSprite = dynamic_cast<Boo::UISprite*>(borderNode ? borderNode->getComponent("UISprite") : nullptr);
    if (borderSprite) {
        const TitleConfig* title = GlobalConfig::getTitleConfig(GlobalData::getTitleId());
        if (title && !title->borderRes.empty()) {
            AvatarFrame::apply(borderSprite, title->borderRes); // border图集已在启动时预载
        } else {
            borderSprite->setTexture(Boo::AssetBuiltinTexture::Default);
        }
    }
}

// 显示武器弹窗(不存在则创建,存在直接show；装备后刷新加成记录与战力显示)
void HomeUI::_showPopupWeapon()
{
    if (!_m_popupWeapon) {
        Boo::Node2D* popup = _createPopupNode("PopupWeapon");
        if (!popup) return;
        _m_popupWeapon = dynamic_cast<PopupWeapon*>(popup->addComponent("PopupWeapon"));
        if (_m_popupWeapon) {
            // 装备武器后按新武器刷新加成记录与战力显示；
            // 总战力变化(武器加成)时播放战力提示特效
            _m_popupWeapon->setOnWeaponUsed([this](int weaponId) {
                refreshGold();
                GlobalData::refreshBonusRecords();
                _refreshPowerDisplay();
            });
            // 未解锁提示接toast显示
            _m_popupWeapon->setOnToast([this](const std::string& msg) {
                showTips(msg);
            });
        }
    }
    if (_m_popupWeapon) {
        _bringPopupToFront(_m_popupWeapon);
        _m_popupWeapon->show();
    }
}

// 显示称号弹窗(不存在则创建,存在直接show；装备后刷新头像边框)
void HomeUI::_showPopupTitle()
{
    if (!_m_popupTitle) {
        Boo::Node2D* popup = _createPopupNode("PopupTitle");
        if (!popup) return;
        _m_popupTitle = dynamic_cast<PopupTitle*>(popup->addComponent("PopupTitle"));
        if (_m_popupTitle) {
            // 装备称号后刷新顶部头像边框与个人信息弹窗头像边框；
            // 总战力变化(称号加成)时播放战力提示特效
            _m_popupTitle->setOnTitleEquipped([this](int titleId) {
                GlobalData::refreshBonusRecords();
                _refreshPowerDisplay();
                _refreshTitleBorder();
                if (_m_popupUserInfo) {
                    _m_popupUserInfo->refreshTitleBorder();
                    _m_popupUserInfo->refreshStats();
                }
            });
            // 未解锁提示接toast显示
            _m_popupTitle->setOnToast([this](const std::string& msg) {
                showTips(msg);
            });
        }
    }
    if (_m_popupTitle) {
        _bringPopupToFront(_m_popupTitle);
        _m_popupTitle->show();
    }
}

// 显示任务弹窗(不存在则创建,存在直接show；内容待定占位)
void HomeUI::_showPopupTask()
{
    if (!_m_popupTask) {
        Boo::Node2D* popup = _createPopupNode("PopupTask");
        if (!popup) return;
        _m_popupTask = dynamic_cast<PopupTask*>(popup->addComponent("PopupTask"));
        if (_m_popupTask) {
            _m_popupTask->setOnRewardsGranted([this](const std::vector<RewardItem>& rewards) {
                _showGrantedRewards(rewards);
                _refreshTaskReddot();
            });
        }
    }
    if (_m_popupTask) {
        _bringPopupToFront(_m_popupTask);
        _m_popupTask->show();
    }
}

// 显示签到弹窗(不存在则创建,存在直接show；内容待定占位)
void HomeUI::_showPopupSignIn()
{
    if (!_m_popupSignIn) {
        Boo::Node2D* popup = _createPopupNode("PopupSignIn");
        if (!popup) return;
        _m_popupSignIn = dynamic_cast<PopupSignIn*>(popup->addComponent("PopupSignIn"));
        if (_m_popupSignIn) {
            _m_popupSignIn->setOnRewardsGranted([this](const std::vector<RewardItem>& rewards) {
                _showGrantedRewards(rewards);
                _refreshSigninReddot();
            });
        }
    }
    if (_m_popupSignIn) {
        _bringPopupToFront(_m_popupSignIn);
        _m_popupSignIn->show();
    }
}

// 刷新签到入口红点(每次进home界面调用)：
// 1.第8天(一轮领完)且已跨天：重置为新一轮第1天并写回缓存
// 2.红点显示条件：当天0点-上次签到时间>=1天(跨天可领)
void HomeUI::_refreshSigninReddot()
{
    if (GlobalData::signinDay >= 8 && GlobalData::isSigninClaimable()) {
        GlobalData::signinDay = 1;
        GlobalData::saveSignInData();
        LOGI("[TowersRising:HomeUI]::signin reset to day 1 (new cycle)");
    }
    bool claimable = GlobalData::isSigninClaimable();
    if (_m_ndSigninReddot) {
        _m_ndSigninReddot->setActive(claimable);
    }
}

// 刷新任务入口红点：任一任务的当前档次已完成且未领取时显示
// (进home界面、任务领取奖励后、清空缓存后调用)
void HomeUI::_refreshTaskReddot()
{
    bool claimable = PopupTask::isTaskClaimable();
    if (_m_ndTaskReddot) {
        _m_ndTaskReddot->setActive(claimable);
    }
}

// 元素升级完成通知(升级弹窗校验金币后调用)
// 扣除金币、应用升级奖励(经验/战力/金币)、升级实际等级、刷新UI并播放升级特效
void HomeUI::onElementUpgraded(const std::string& name,int fromLevel,int toLevel,int cost)
{
    (void)cost;
    if(toLevel!=fromLevel+1) return;
    const auto result=GlobalData::tryUpgradeElement(name,fromLevel);
    if(!result.applied) {showTips("暂时无法升级");return;}
    showReward(result.rewards);
    _tryPlayerLevelUp();
    refreshGold();refreshStamina();_refreshExpProgress();_refreshPowerDisplay();
    _refreshMapLevels();_refreshMapUpgrade();
    _playUpgradeEffect(name,[this](){_refreshMapLevels();_refreshMapUpgrade();});
}


// 应用元素升级奖励(fromLevel为升级前等级，与查消耗同源)：
// 宅院取HomeConfig(rewardExp/rewardPower/rewardGold/rewardStamina)，
// 其余元素取HomeElementConfig(rewardExp/rewardPower/rewardStamina)，
// 奖励入账后经验满足条件则连续升级



// =========================================================================
// 升级特效：由HomeMap在元素位置创建节点播放帧动画，完毕后由组件自动销毁
// =========================================================================

void HomeUI::_playUpgradeEffect(const std::string& name, std::function<void()> middleCall)
{
    HomeMap* map = _getHomeMap();
    if (!map) return;
    map->playUpgradeEffect(name, middleCall);
}

// 刷新地图元素升级图标显示：满足升级规则(宅院牵引/满级判定)且金币足够的显示，否则隐藏
void HomeUI::_refreshMapUpgrade()
{
    if (HomeMap* map = _getHomeMap()) map->refreshUpgradeHints();
}

void HomeUI::_createUIElements()
{
    Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
    if (!node) return;

    // UI 容器节点 (layout.json: x=-2, y=0)
    Boo::Node2D* uiNode = new Boo::Node2D("UI");
    uiNode->setPosition(-2.0f, 0.0f, 0.0f);
    uiNode->setSize(720.0f, 1280.0f);  // layout.json: width=726, height=1286
    uiNode->setAnchor(0.5f, 0.5f);

    _m_ndUIRoot->addChild(uiNode);

    // Decor1 - 装饰图1 (56x169) 左边界贴界面左边界，y=350
    Boo::Node2D* decor1Node = new Boo::Node2D("Decor1");
    decor1Node->setPosition(-332.0f, 350.0f, 0.0f);  // x = -360 + 56/2
    decor1Node->setSize(56.0f, 169.0f);
    decor1Node->setAnchor(0.5f, 0.5f);
    uiNode->addChild(decor1Node);
    Boo::UISprite* decor1Sprite = dynamic_cast<Boo::UISprite*>(decor1Node->addComponent("UISprite"));
    if (decor1Sprite) {
        // decor1Sprite->setMaterial("shader/ui.mtl");
        decor1Sprite->setAtlasFrame("images/home/home-atlas.atlas", "Decor1.png");
    }

    // Decor2 - 装饰图2 (132x216) 右边界贴界面右边界，y=600
    Boo::Node2D* decor2Node = new Boo::Node2D("Decor2");
    decor2Node->setPosition(294.0f, 600.0f, 0.0f);  // x = 360 - 132/2
    decor2Node->setSize(132.0f, 216.0f);
    decor2Node->setAnchor(0.5f, 0.5f);
    uiNode->addChild(decor2Node);
    Boo::UISprite* decor2Sprite = dynamic_cast<Boo::UISprite*>(decor2Node->addComponent("UISprite"));
    if (decor2Sprite) {
        // decor2Sprite->setMaterial("shader/ui.mtl");
        decor2Sprite->setAtlasFrame("images/home/home-atlas.atlas", "Decor2.png");
    }

    // Decor3 - 左侧梅花树装扮(56x169) 左边界贴界面左边界，靠下
    Boo::Node2D* decor3Node = new Boo::Node2D("Decor3");
    decor3Node->setPosition(-332.0f, -420.0f, 0.0f);  // x = -360 + 56/2
    decor3Node->setSize(56.0f, 169.0f);
    decor3Node->setAnchor(0.5f, 0.5f);
    uiNode->addChild(decor3Node);
    Boo::UISprite* decor3Sprite = dynamic_cast<Boo::UISprite*>(decor3Node->addComponent("UISprite"));
    if (decor3Sprite) {
        // decor3Sprite->setMaterial("shader/ui.mtl");
        decor3Sprite->setAtlasFrame("images/home/home-atlas.atlas", "Decor3.png");
    }

    // Decor4 - 右侧梅花树装扮(132x216) 右边界贴界面右边界，靠下
    Boo::Node2D* decor4Node = new Boo::Node2D("Decor4");
    decor4Node->setPosition(294.0f, -420.0f, 0.0f);  // x = 360 - 132/2
    decor4Node->setSize(132.0f, 216.0f);
    decor4Node->setAnchor(0.5f, 0.5f);
    uiNode->addChild(decor4Node);
    Boo::UISprite* decor4Sprite = dynamic_cast<Boo::UISprite*>(decor4Node->addComponent("UISprite"));
    if (decor4Sprite) {
        // decor4Sprite->setMaterial("shader/ui.mtl");
        decor4Sprite->setAtlasFrame("images/home/home-atlas.atlas", "Decor4.png");
    }

    // 战力变化特效节点：预创建并绑定组件(组件OnAwake内默认隐藏)，_showPowerEffect复用show显示
    Boo::Node2D* fxPowerNode = new Boo::Node2D("EffectUpgradePower");
    // 提示条高56，向上移动自身高度的一半，避免遮挡顶部信息。
    fxPowerNode->setPosition(0.0f, 408.0f, 0.0f);
    fxPowerNode->setSize(260.0f, 56.0f);
    fxPowerNode->setAnchor(0.5f, 0.5f);
    _m_ndTips->addChild(fxPowerNode);
    _m_effectPower = dynamic_cast<EffectUpgradePower*>(fxPowerNode->addComponent("EffectUpgradePower"));

    // BtnChallenge - 挑战按钮 (x=0, y=-383.5 整体下移40, 宽度=316.25再增加五分之一)
    Boo::Node2D* btnChallengeNode = new Boo::Node2D("BtnChallenge");
    btnChallengeNode->setPosition(0.0f, -383.5f, 0.0f);
    btnChallengeNode->setSize(379.5f, 102.5f);
    btnChallengeNode->setAnchor(0.5f, 0.5f);
    _m_ndUIRoot->addChild(btnChallengeNode);
    Boo::UISprite* btnChallengeSprite = dynamic_cast<Boo::UISprite*>(btnChallengeNode->addComponent("UISprite"));
    if (btnChallengeSprite) {
        // btnChallengeSprite->setMaterial("shader/ui.mtl");
		btnChallengeSprite->setAtlasFrame("images/home/home-atlas.atlas", "BtnClick.png");
    }

    // 挑战按钮文字：开始挑战(黑色70号，水平居中，稍上移给下方体力提示留空间)
    Boo::Node2D* btnChallengeTextNode = new Boo::Node2D("Text");
    btnChallengeTextNode->setPosition(0.0f, 10.0f, 0.0f);
    btnChallengeTextNode->setSize(330.0f, 90.0f);
    btnChallengeTextNode->setAnchor(0.5f, 0.5f);
    btnChallengeNode->addChild(btnChallengeTextNode);
    Boo::UIBMFontText* btnChallengeText = dynamic_cast<Boo::UIBMFontText*>(btnChallengeTextNode->addComponent("UIBMFontText"));
    if (btnChallengeText) {
        // btnChallengeText->setMaterial("shader/ui.mtl");
        btnChallengeText->setBMFont("fonts/ink.fnt");
        btnChallengeText->setSize(70);
        btnChallengeText->setLineHeight(70);
        btnChallengeText->setColor(TextColors::White);
        btnChallengeText->setText("开始挑战");
    }

    // 体力消耗提示：主文字正下方居中，绿色42号字
    Boo::Node2D* staminaCostNode = new Boo::Node2D("StaminaCost");
    staminaCostNode->setPosition(0.0f, -30.0f, 0.0f);
    staminaCostNode->setSize(220.0f, 42.0f);
    staminaCostNode->setAnchor(0.5f, 0.5f);   // 中心对齐定位点
    btnChallengeNode->addChild(staminaCostNode);
    Boo::UIBMFontText* staminaCostText = dynamic_cast<Boo::UIBMFontText*>(staminaCostNode->addComponent("UIBMFontText"));
    if (staminaCostText) {
        // staminaCostText->setMaterial("shader/ui.mtl");
        staminaCostText->setBMFont("fonts/ink.fnt");
        staminaCostText->setSize(42);
        staminaCostText->setLineHeight(42);
        staminaCostText->setColor(TextColors::Negative);
        staminaCostText->setText("体力：-"+std::to_string(static_cast<int>(GlobalConfig::rule("entry_stamina_cost"))));
    }
    _m_ndBtnChallenge = btnChallengeNode;

    // 挑战按钮：使用UIButton组件，点击回调进入game场景
    btnChallengeNode->addComponent("UIButton");
    Boo::UIButton* btnChallenge = dynamic_cast<Boo::UIButton*>(btnChallengeNode->getComponent("UIButton"));
    btnChallenge->setType(Boo::EUIButtonType::Scale);
    if (btnChallenge) {
        btnChallenge->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
            Boo::audioManager->playSound("audios/button.mp3");
            const int cost=static_cast<int>(GlobalConfig::rule("entry_stamina_cost"));
            if (GlobalData::getPlayerStamina() < cost) {

                showTips("体力不足");
                return;
            }
            GlobalData::setPlayerStamina(GlobalData::getPlayerStamina() - cost);
            LOGI("[TowersRising:HomeUI]::challenge cost=%d, remaining stamina=%d",cost,GlobalData::getPlayerStamina());
            if (TowersRising::getInstance()) {
                TowersRising::getInstance()->openGameScene();
            }
        });
    }

    // 当前战力显示：位于关卡显示(-220.5)与挑战按钮(-383.5)之间，"当前战力:"黑色 + 数值红色，50号
    // BMFont文本以节点位置为中心渲染(anchor不参与绘制)，两节点位置由_layoutPowerDisplay按实测宽度统一布局
    Boo::Node2D* powerDisplayNode = new Boo::Node2D("PowerDisplay");
    powerDisplayNode->setPosition(0.0f, -293.0f, 0.0f);
    powerDisplayNode->setSize(360.0f, 50.0f);
    powerDisplayNode->setAnchor(0.5f, 0.5f);
    _m_ndUIRoot->addChild(powerDisplayNode);
    // 标签："当前战力:"黑色
    Boo::Node2D* pdLabelNode = new Boo::Node2D("PowerDisplayLabel");
    pdLabelNode->setPosition(0.0f, 0.0f, 0.0f);
    pdLabelNode->setAnchor(0.5f, 0.5f);
    powerDisplayNode->addChild(pdLabelNode);
    Boo::UIBMFontText* pdLabelText = dynamic_cast<Boo::UIBMFontText*>(pdLabelNode->addComponent("UIBMFontText"));
    if (pdLabelText) {
        // pdLabelText->setMaterial("shader/ui.mtl");
        pdLabelText->setBMFont("fonts/ink.fnt");
        pdLabelText->setSize(50);
        pdLabelText->setLineHeight(50);
        pdLabelText->setColor(TextColors::Normal);
        pdLabelText->setText("当前战力:");
    }
    // 数值：红色，紧挨标签右侧
    Boo::Node2D* pdValueNode = new Boo::Node2D("PowerDisplayValue");
    pdValueNode->setPosition(0.0f, 0.0f, 0.0f);
    pdValueNode->setAnchor(0.5f, 0.5f);
    powerDisplayNode->addChild(pdValueNode);
    Boo::UIBMFontText* pdValueText = dynamic_cast<Boo::UIBMFontText*>(pdValueNode->addComponent("UIBMFontText"));
    if (pdValueText) {
        // pdValueText->setMaterial("shader/ui.mtl");
        pdValueText->setBMFont("fonts/ink.fnt");
        pdValueText->setSize(50);
        pdValueText->setLineHeight(50);
        pdValueText->setColor(TextColors::Positive);
        // 战力显示：基础值叠加所有加成后的最终值
        pdValueText->setText(std::to_string(GlobalData::getFinalCombatPower()));
    }
    // 按"标签+数值"实测宽度整体居中布局(标签右缘与数值左缘间隔6px)
    _layoutPowerDisplay(pdLabelNode, pdValueNode);
    _m_ndPowerDisplayValue = pdValueNode;

    // 卷轴按钮组(统一底图+字库动态文字): 左侧公告(上)/签到(中)/设置(下)，右侧任务(上)/武器(中)/角色(下)
    _createScrollBtn("BtnNotice", 235.0f, 584.5f, "公", "告");
    _createScrollBtn("BtnSignIn", -302.0f, 402.0f, "签", "到");
    _createScrollBtn("BtnSetting", 306.0f, 584.5f, "设", "置");
    _createScrollBtn("BtnTask", -302.0f, 223.0f, "任", "务");
    _createScrollBtn("BtnWeapon", 306.0f, 402.0f, "武", "器");
    _createScrollBtn("BtnRole", 306.0f, 223.0f, "角", "色");

    // 签到入口红点(64x64透明贴图，以24x24显示；挂BtnSignIn右上角，可领时显示)
    Boo::Node2D* uiNodeSignin = dynamic_cast<Boo::Node2D*>(_m_ndUIRoot->getChildByName("UI"));
    Boo::Node2D* signinBtnNode = uiNodeSignin ? dynamic_cast<Boo::Node2D*>(uiNodeSignin->getChildByName("BtnSignIn")) : nullptr;
    if (signinBtnNode) {
        _m_ndSigninReddot = new Boo::Node2D("Reddot");
        signinBtnNode->addChild(_m_ndSigninReddot);
        _m_ndSigninReddot->setPosition(22.0f, 74.0f, 0.0f); // 按钮右上角(按钮64x171)
        _m_ndSigninReddot->setSize(24.0f, 24.0f);
        _m_ndSigninReddot->setAnchor(0.5f, 0.5f);
        Boo::UISprite* reddotSprite = dynamic_cast<Boo::UISprite*>(_m_ndSigninReddot->addComponent("UISprite"));
        if (reddotSprite) {
            // reddotSprite->setMaterial("shader/ui.mtl");
            reddotSprite->setAtlasFrame("images/home/home-atlas.atlas", "red-dot.png");
        }
        _m_ndSigninReddot->setActive(false);
    }

    // 任务入口红点(挂BtnTask右上角，规格同签到；有可领取任务时显示)
    Boo::Node2D* uiNodeTask = dynamic_cast<Boo::Node2D*>(_m_ndUIRoot->getChildByName("UI"));
    Boo::Node2D* taskBtnNode = uiNodeTask ? dynamic_cast<Boo::Node2D*>(uiNodeTask->getChildByName("BtnTask")) : nullptr;
    if (taskBtnNode) {
        _m_ndTaskReddot = new Boo::Node2D("Reddot");
        taskBtnNode->addChild(_m_ndTaskReddot);
        _m_ndTaskReddot->setPosition(22.0f, 74.0f, 0.0f); // 按钮右上角(按钮64x171)
        _m_ndTaskReddot->setSize(24.0f, 24.0f);
        _m_ndTaskReddot->setAnchor(0.5f, 0.5f);
        Boo::UISprite* taskReddotSprite = dynamic_cast<Boo::UISprite*>(_m_ndTaskReddot->addComponent("UISprite"));
        if (taskReddotSprite) {
            // taskReddotSprite->setMaterial("shader/ui.mtl");
            taskReddotSprite->setAtlasFrame("images/home/home-atlas.atlas", "red-dot.png");
        }
        _m_ndTaskReddot->setActive(false);
    }

    // 公告/设置/角色/任务/签到按钮：挂UIButton，点击弹出对应弹窗
    struct PopupBtnDef {
        const char* nodeTag;
        void (HomeUI::*showFn)();
    };
    const PopupBtnDef popupBtns[] = {
        {"BtnNotice", &HomeUI::_showPopupNotice},
        {"BtnSetting", &HomeUI::_showPopupSetting},
        {"BtnRole", &HomeUI::_showPopupRole},
        {"BtnTask", &HomeUI::_showPopupTask},
        {"BtnSignIn", &HomeUI::_showPopupSignIn},
        {"BtnWeapon", &HomeUI::_showPopupWeapon},
    };
    Boo::Node2D* uiNodeBtns = dynamic_cast<Boo::Node2D*>(_m_ndUIRoot->getChildByName("UI"));
    if (uiNodeBtns) {
        for (const auto& def : popupBtns) {
            Boo::Node2D* btnNode = dynamic_cast<Boo::Node2D*>(uiNodeBtns->getChildByName(def.nodeTag));
            if (!btnNode) continue;
            btnNode->addComponent("UIButton");
            Boo::UIButton* btn = dynamic_cast<Boo::UIButton*>(btnNode->getComponent("UIButton"));
            btn->setType(Boo::EUIButtonType::Scale);
            if (btn) {
                btn->setOnClickListener([this, def](Boo::FNodeTouchEvent& event) {
                    Boo::audioManager->playSound("audios/button.mp3");
                    (this->*def.showFn)();
                });
            }
        }
    }

    // MapScale - 地图缩放滑块组 (x=321, y=-160, w=32, h=208)
    Boo::Node2D* mapScaleNode = new Boo::Node2D("MapScale");
    mapScaleNode->setPosition(321.0f, -160.0f, 0.0f);
    mapScaleNode->setSize(32.0f, 208.0f);
    mapScaleNode->setAnchor(0.5f, 0.5f);
    uiNode->addChild(mapScaleNode);

    // MapScaleSlideAdd - 放大按钮 (x=0, y=-91, w=26, h=26)
    Boo::Node2D* mapScaleAddNode = new Boo::Node2D("MapScaleSlideAdd");
    mapScaleAddNode->setPosition(0.0f, -91.0f, 0.0f);
    mapScaleAddNode->setSize(26.0f, 26.0f);
    mapScaleAddNode->setAnchor(0.5f, 0.5f);
    mapScaleNode->addChild(mapScaleAddNode);
    Boo::UISprite* mapScaleAddSprite = dynamic_cast<Boo::UISprite*>(mapScaleAddNode->addComponent("UISprite"));
    if (mapScaleAddSprite) {
        // mapScaleAddSprite->setMaterial("shader/ui.mtl");
        mapScaleAddSprite->setAtlasFrame("images/home/home-atlas.atlas", "MapScaleSlideAdd.png");
    }

    // MapScaleSlideSub - 缩小按钮 (x=0, y=101.5, w=28, h=5)
    Boo::Node2D* mapScaleSubNode = new Boo::Node2D("MapScaleSlideSub");
    mapScaleSubNode->setPosition(0.0f, 101.5f, 0.0f);
    mapScaleSubNode->setSize(28.0f, 5.0f);
    mapScaleSubNode->setAnchor(0.5f, 0.5f);
    mapScaleNode->addChild(mapScaleSubNode);
    Boo::UISprite* mapScaleSubSprite = dynamic_cast<Boo::UISprite*>(mapScaleSubNode->addComponent("UISprite"));
    if (mapScaleSubSprite) {
        // mapScaleSubSprite->setMaterial("shader/ui.mtl");
        mapScaleSubSprite->setAtlasFrame("images/home/home-atlas.atlas", "MapScaleSlideSub.png");
    }

    // MapScaleSlidePanel - 滑动轨道 (x=0, y=8, w=32, h=166)
    Boo::Node2D* mapScalePanelNode = new Boo::Node2D("MapScaleSlidePanel");
    mapScalePanelNode->setPosition(0.0f, 8.0f, 0.0f);
    mapScalePanelNode->setSize(32.0f, 166.0f);
    mapScalePanelNode->setAnchor(0.5f, 0.5f);
    mapScaleNode->addChild(mapScalePanelNode);
    Boo::UISprite* mapScalePanelSprite = dynamic_cast<Boo::UISprite*>(mapScalePanelNode->addComponent("UISprite"));
    if (mapScalePanelSprite) {
        // mapScalePanelSprite->setMaterial("shader/ui.mtl");
        mapScalePanelSprite->setAtlasFrame("images/home/home-atlas.atlas", "MapScaleSlidePanel.png");
    }

    // MapScaleSlideBar - 滑块 (作为Panel子节点，初始在轨道中心，即进度0.5)
    Boo::Node2D* mapScaleBarNode = new Boo::Node2D("MapScaleSlideBar");
    mapScaleBarNode->setPosition(0.0f, 0.0f, 0.0f);
    mapScaleBarNode->setSize(30.0f, 23.0f);
    mapScaleBarNode->setAnchor(0.5f, 0.5f);
    mapScalePanelNode->addChild(mapScaleBarNode);
    Boo::UISprite* mapScaleBarSprite = dynamic_cast<Boo::UISprite*>(mapScaleBarNode->addComponent("UISprite"));
    if (mapScaleBarSprite) {
        // mapScaleBarSprite->setMaterial("shader/ui.mtl");
        mapScaleBarSprite->setAtlasFrame("images/home/home-atlas.atlas", "MapScaleSlideBar.png");
    }

    // UISlider - 纵向滑动条组件（绑定在轨道Panel上，拖动滑块返回0-1进度）
    Boo::UISlider* mapScaleSlider = dynamic_cast<Boo::UISlider*>(mapScalePanelNode->addComponent("UISlider"));
    if (mapScaleSlider) {
        mapScaleSlider->setDirection(Boo::EUISliderDirection::Vertical);
        mapScaleSlider->setBarNode("MapScaleSlideBar");
        // 地图缩放：组件约定纵向上=0下=1，滑块越往下地图越大
        mapScaleSlider->setOnProgressChanged([this](float progress) {
            setMapScale(progress);
        });
    }

    // Level - 关卡等级组 (x=4, y=-220.5, w=212, h=69)
    Boo::Node2D* levelNode = new Boo::Node2D("Level");
    levelNode->setPosition(4.0f, -220.5f, 0.0f);
    levelNode->setSize(212.0f, 69.0f);
    levelNode->setAnchor(0.5f, 0.5f);
    uiNode->addChild(levelNode);

    // LevelNext - 下一等级 (x=81.5, y=-3, 统一LevelPanel图67x69整体缩小0.15)
    Boo::Node2D* levelNextNode = new Boo::Node2D("LevelNext");
    levelNextNode->setPosition(81.5f, -3.0f, 0.0f);
    levelNextNode->setSize(56.95f, 58.65f);
    levelNextNode->setAnchor(0.5f, 0.5f);
    levelNode->addChild(levelNextNode);
    Boo::UISprite* levelNextSprite = dynamic_cast<Boo::UISprite*>(levelNextNode->addComponent("UISprite"));
    if (levelNextSprite) {
        // levelNextSprite->setMaterial("shader/ui.mtl");
        levelNextSprite->setAtlasFrame("images/home/home-atlas.atlas", "LevelPanel.png");
    }
    // 下一关内：上"关卡"标签(game.fnt黑) + 下等级数值(en.fnt深红)
    Boo::Node2D* levelNextLabelNode = new Boo::Node2D("LevelLabel");
    levelNextLabelNode->setPosition(0.0f, 11.0f, 0.0f);
    levelNextLabelNode->setSize(40.0f, 18.0f);
    levelNextLabelNode->setAnchor(0.5f, 0.5f);
    levelNextNode->addChild(levelNextLabelNode);
    Boo::UIBMFontText* levelNextLabelText = dynamic_cast<Boo::UIBMFontText*>(levelNextLabelNode->addComponent("UIBMFontText"));
    if (levelNextLabelText) {
        // levelNextLabelText->setMaterial("shader/ui.mtl");
        levelNextLabelText->setBMFont("fonts/ink.fnt");
        levelNextLabelText->setSize(32);
        levelNextLabelText->setLineHeight(32);
        levelNextLabelText->setColor(TextColors::Normal);
        levelNextLabelText->setText("关卡");
    }
    Boo::Node2D* levelNextNumNode = new Boo::Node2D("LevelNum");
    levelNextNumNode->setPosition(0.0f, -6.0f, 0.0f);
    levelNextNumNode->setSize(40.0f, 22.0f);
    levelNextNumNode->setAnchor(0.5f, 0.5f);
    levelNextNode->addChild(levelNextNumNode);
    Boo::UIBMFontText* levelNextNumText = dynamic_cast<Boo::UIBMFontText*>(levelNextNumNode->addComponent("UIBMFontText"));
    if (levelNextNumText) {
        // levelNextNumText->setMaterial("shader/ui.mtl");
        levelNextNumText->setBMFont("fonts/ink.fnt");
        levelNextNumText->setSize(36);
        levelNextNumText->setLineHeight(36);
        levelNextNumText->setColor(TextColors::Positive);
        levelNextNumText->setText(std::to_string(GlobalData::gameLevel + 2));
    }

    // LevelNow - 当前等级 (x=-0.5, y=0, 统一LevelPanel图67x69原尺寸)
    Boo::Node2D* levelNowNode = new Boo::Node2D("LevelNow");
    levelNowNode->setPosition(-0.5f, 0.0f, 0.0f);
    levelNowNode->setSize(67.0f, 69.0f);
    levelNowNode->setAnchor(0.5f, 0.5f);
    levelNode->addChild(levelNowNode);
    Boo::UISprite* levelNowSprite = dynamic_cast<Boo::UISprite*>(levelNowNode->addComponent("UISprite"));
    if (levelNowSprite) {
        // levelNowSprite->setMaterial("shader/ui.mtl");
        levelNowSprite->setAtlasFrame("images/home/home-atlas.atlas", "LevelPanel.png");
    }
    // 当前关内：上"关卡"标签(game.fnt黑) + 下等级数值(en.fnt深红)
    Boo::Node2D* levelNowLabelNode = new Boo::Node2D("LevelLabel");
    levelNowLabelNode->setPosition(0.0f, 15.0f, 0.0f);
    levelNowLabelNode->setSize(44.0f, 20.0f);
    levelNowLabelNode->setAnchor(0.5f, 0.5f);
    levelNowNode->addChild(levelNowLabelNode);
    Boo::UIBMFontText* levelNowLabelText = dynamic_cast<Boo::UIBMFontText*>(levelNowLabelNode->addComponent("UIBMFontText"));
    if (levelNowLabelText) {
        // levelNowLabelText->setMaterial("shader/ui.mtl");
        levelNowLabelText->setBMFont("fonts/ink.fnt");
        levelNowLabelText->setSize(36);
        levelNowLabelText->setLineHeight(36);
        levelNowLabelText->setColor(TextColors::Normal);
        levelNowLabelText->setText("关卡");
    }
    Boo::Node2D* levelNowNumNode = new Boo::Node2D("LevelNum");
    levelNowNumNode->setPosition(0.0f, -8.0f, 0.0f);
    levelNowNumNode->setSize(44.0f, 26.0f);
    levelNowNumNode->setAnchor(0.5f, 0.5f);
    levelNowNode->addChild(levelNowNumNode);
    Boo::UIBMFontText* levelNowNumText = dynamic_cast<Boo::UIBMFontText*>(levelNowNumNode->addComponent("UIBMFontText"));
    if (levelNowNumText) {
        // levelNowNumText->setMaterial("shader/ui.mtl");
        levelNowNumText->setBMFont("fonts/ink.fnt");
        levelNowNumText->setSize(39);
        levelNowNumText->setLineHeight(39);
        levelNowNumText->setColor(TextColors::Positive);
        levelNowNumText->setText(std::to_string(GlobalData::gameLevel + 1));
    }

    // LevelPre - 上一等级 (x=-83, y=-2, 统一LevelPanel图67x69整体缩小0.15)
    Boo::Node2D* levelPreNode = new Boo::Node2D("LevelPre");
    levelPreNode->setPosition(-83.0f, -2.0f, 0.0f);
    levelPreNode->setSize(56.95f, 58.65f);
    levelPreNode->setAnchor(0.5f, 0.5f);
    levelNode->addChild(levelPreNode);
    Boo::UISprite* levelPreSprite = dynamic_cast<Boo::UISprite*>(levelPreNode->addComponent("UISprite"));
    if (levelPreSprite) {
        // levelPreSprite->setMaterial("shader/ui.mtl");
        levelPreSprite->setAtlasFrame("images/home/home-atlas.atlas", "LevelPanel.png");
    }
    // 第一关(gameLevel=0)无上一关，整体隐藏
    if (GlobalData::gameLevel <= 0) {
        levelPreNode->setActive(false);
    } else {
        // 上一关内：上"关卡"标签(game.fnt黑) + 下等级数值(en.fnt深红)
        Boo::Node2D* levelPreLabelNode = new Boo::Node2D("LevelLabel");
        levelPreLabelNode->setPosition(0.0f, 10.0f, 0.0f);
        levelPreLabelNode->setSize(40.0f, 18.0f);
        levelPreLabelNode->setAnchor(0.5f, 0.5f);
        levelPreNode->addChild(levelPreLabelNode);
        Boo::UIBMFontText* levelPreLabelText = dynamic_cast<Boo::UIBMFontText*>(levelPreLabelNode->addComponent("UIBMFontText"));
        if (levelPreLabelText) {
            // levelPreLabelText->setMaterial("shader/ui.mtl");
            levelPreLabelText->setBMFont("fonts/ink.fnt");
        levelPreLabelText->setSize(32);
        levelPreLabelText->setLineHeight(32);
            levelPreLabelText->setColor(TextColors::Normal);
            levelPreLabelText->setText("关卡");
        }
        Boo::Node2D* levelPreNumNode = new Boo::Node2D("LevelNum");
        levelPreNumNode->setPosition(0.0f, -5.0f, 0.0f);
        levelPreNumNode->setSize(40.0f, 22.0f);
        levelPreNumNode->setAnchor(0.5f, 0.5f);
        levelPreNode->addChild(levelPreNumNode);
        Boo::UIBMFontText* levelPreNumText = dynamic_cast<Boo::UIBMFontText*>(levelPreNumNode->addComponent("UIBMFontText"));
        if (levelPreNumText) {
            // levelPreNumText->setMaterial("shader/ui.mtl");
            levelPreNumText->setBMFont("fonts/ink.fnt");
            levelPreNumText->setSize(36);
            levelPreNumText->setLineHeight(36);
            levelPreNumText->setColor(TextColors::Positive);
            levelPreNumText->setText(std::to_string(GlobalData::gameLevel));
        }
    }

    // UerInfo - 用户信息 (x=-165.5, y=548, w=335, h=116)
    Boo::Node2D* userInfoNode = new Boo::Node2D("UerInfo");
    userInfoNode->setPosition(-165.5f, 548.0f, 0.0f);
    userInfoNode->setSize(335.0f, 116.0f);
    userInfoNode->setAnchor(0.5f, 0.5f);
    uiNode->addChild(userInfoNode);

    // UserInofGoldtPanel - 金币框 (x=2.5, y=10, w=131, h=35)
    Boo::Node2D* goldPanelNode = new Boo::Node2D("UserInofGoldtPanel");
    goldPanelNode->setPosition(2.5f, 10.0f, 0.0f);
    goldPanelNode->setSize(131.0f, 35.0f);
    goldPanelNode->setAnchor(0.5f, 0.5f);
    userInfoNode->addChild(goldPanelNode);
    Boo::UISprite* goldPanelSprite = dynamic_cast<Boo::UISprite*>(goldPanelNode->addComponent("UISprite"));
    if (goldPanelSprite) {
        // goldPanelSprite->setMaterial("shader/ui.mtl");
        goldPanelSprite->setAtlasFrame("images/home/home-atlas.atlas", "UserInofPanel.png");
    }

    // 金币框内：左侧"金币"标签(game.fnt黑) + 右侧数值(en.fnt深红)
    Boo::Node2D* goldLabelNode = new Boo::Node2D("GoldLabel");
    goldLabelNode->setPosition(-25.0f, -1.0f, 0.0f);
    goldLabelNode->setSize(50.0f, 28.0f);
    goldLabelNode->setAnchor(0.5f, 0.5f);
    goldPanelNode->addChild(goldLabelNode);
    Boo::UIBMFontText* goldLabelText = dynamic_cast<Boo::UIBMFontText*>(goldLabelNode->addComponent("UIBMFontText"));
    if (goldLabelText) {
        // goldLabelText->setMaterial("shader/ui.mtl");
        goldLabelText->setBMFont("fonts/ink.fnt");
        goldLabelText->setSize(37);
        goldLabelText->setLineHeight(37);
        goldLabelText->setColor(TextColors::Normal);
        goldLabelText->setText("金币");
    }

    _m_ndGoldValue = new Boo::Node2D("GoldValue");
    _m_ndGoldValue->setPosition(21.0f, -1.0f, 0.0f);
    _m_ndGoldValue->setSize(70.0f, 26.0f);
    _m_ndGoldValue->setAnchor(0.5f, 0.5f);
    goldPanelNode->addChild(_m_ndGoldValue);
    Boo::UIBMFontText* goldValueText = dynamic_cast<Boo::UIBMFontText*>(_m_ndGoldValue->addComponent("UIBMFontText"));
    if (goldValueText) {
        // goldValueText->setMaterial("shader/ui.mtl");
        goldValueText->setBMFont("fonts/ink.fnt");
        goldValueText->setSize(36);
        goldValueText->setLineHeight(36);
        goldValueText->setColor(TextColors::Positive);
    }

    // UserInofPowerPanel - 体力框 (x=140, y=10, w=131, h=35)，与金币框水平并排
    Boo::Node2D* powerPanelNode = new Boo::Node2D("UserInofPowerPanel");
    powerPanelNode->setPosition(140.0f, 10.0f, 0.0f);
    powerPanelNode->setSize(131.0f, 35.0f);
    powerPanelNode->setAnchor(0.5f, 0.5f);
    userInfoNode->addChild(powerPanelNode);
    Boo::UISprite* powerPanelSprite = dynamic_cast<Boo::UISprite*>(powerPanelNode->addComponent("UISprite"));
    if (powerPanelSprite) {
        // powerPanelSprite->setMaterial("shader/ui.mtl");
        powerPanelSprite->setAtlasFrame("images/home/home-atlas.atlas", "UserInofPanel.png");
    }

    // 体力框内：左侧"体力"标签(game.fnt黑) + 右侧数值(en.fnt深红)
    Boo::Node2D* powerLabelNode = new Boo::Node2D("PowerLabel");
    powerLabelNode->setPosition(-25.0f, -1.0f, 0.0f);
    powerLabelNode->setSize(50.0f, 28.0f);
    powerLabelNode->setAnchor(0.5f, 0.5f);
    powerPanelNode->addChild(powerLabelNode);
    Boo::UIBMFontText* powerLabelText = dynamic_cast<Boo::UIBMFontText*>(powerLabelNode->addComponent("UIBMFontText"));
    if (powerLabelText) {
        // powerLabelText->setMaterial("shader/ui.mtl");
        powerLabelText->setBMFont("fonts/ink.fnt");
        powerLabelText->setSize(37);
        powerLabelText->setLineHeight(37);
        powerLabelText->setColor(TextColors::Normal);
        powerLabelText->setText("体力");
    }

    _m_ndStaminaValue = new Boo::Node2D("PowerValue");
    _m_ndStaminaValue->setPosition(21.0f, -1.0f, 0.0f);
    _m_ndStaminaValue->setSize(70.0f, 26.0f);
    _m_ndStaminaValue->setAnchor(0.5f, 0.5f);
    powerPanelNode->addChild(_m_ndStaminaValue);
    Boo::UIBMFontText* powerValueText = dynamic_cast<Boo::UIBMFontText*>(_m_ndStaminaValue->addComponent("UIBMFontText"));
    if (powerValueText) {
        // powerValueText->setMaterial("shader/ui.mtl");
        powerValueText->setBMFont("fonts/ink.fnt");
        powerValueText->setSize(36);
        powerValueText->setLineHeight(36);
        powerValueText->setColor(TextColors::Positive);
    }

    // UserInofExpBg - 经验条背景 (x=51.5, y=44.5, w=232, h=19)
    Boo::Node2D* expBgNode = new Boo::Node2D("UserInofExpBg");
    expBgNode->setPosition(51.5f, 44.5f, 0.0f);
    expBgNode->setSize(232.0f, 19.0f);
    expBgNode->setAnchor(0.5f, 0.5f);
    userInfoNode->addChild(expBgNode);
    Boo::UISprite* expBgSprite = dynamic_cast<Boo::UISprite*>(expBgNode->addComponent("UISprite"));
    if (expBgSprite) {
        // expBgSprite->setMaterial("shader/ui.mtl");
        expBgSprite->setAtlasFrame("images/home/home-atlas.atlas", "UserInofExpBg.png");
    }

    // UserInofExpBar - 经验条 (w=216, h=12)
    // 左对齐锚点，左边缘固定，宽度随进度变化(refreshExpBar中刷新)
    _m_ndExpBar = new Boo::Node2D("UserInofExpBar");
    _m_ndExpBar->setPosition(-61.5f, 45.0f, 0.0f);
    _m_ndExpBar->setSize(216.0f, 12.0f);
    _m_ndExpBar->setAnchor(0.0f, 0.5f);
    userInfoNode->addChild(_m_ndExpBar);
    Boo::UISprite* expBarSprite = dynamic_cast<Boo::UISprite*>(_m_ndExpBar->addComponent("UISprite"));
    if (expBarSprite) {
        // expBarSprite->setMaterial("shader/ui.mtl");
        expBarSprite->setAtlasFrame("images/home/home-atlas.atlas", "UserInofExpBar.png");
    }

    // 经验条右侧文本(与条右端留出间距)："经验"(黑) + 占比"80%"(深红)
    // 条右端在154.5，"经验"从168起(左对齐锚点，26号两字宽约50)，百分比从224起与其留6px间距
    Boo::Node2D* expLabelNode = new Boo::Node2D("ExpLabel");
    expLabelNode->setPosition(168.0f, 44.0f, 0.0f);
    expLabelNode->setSize(48.0f, 26.0f);
    expLabelNode->setAnchor(0.0f, 0.5f);
    userInfoNode->addChild(expLabelNode);
    Boo::UIBMFontText* expLabelText = dynamic_cast<Boo::UIBMFontText*>(expLabelNode->addComponent("UIBMFontText"));
    if (expLabelText) {
        // expLabelText->setMaterial("shader/ui.mtl");
        expLabelText->setBMFont("fonts/ink.fnt");
        expLabelText->setSize(36);
        expLabelText->setLineHeight(36);
        expLabelText->setColor(TextColors::Normal);
        expLabelText->setText("经验");
    }

    _m_ndExpPercent = new Boo::Node2D("ExpPercent");
    _m_ndExpPercent->setPosition(224.0f, 44.0f, 0.0f);
    _m_ndExpPercent->setSize(52.0f, 26.0f);
    _m_ndExpPercent->setAnchor(0.0f, 0.5f);
    userInfoNode->addChild(_m_ndExpPercent);
    Boo::UIBMFontText* expPercentText = dynamic_cast<Boo::UIBMFontText*>(_m_ndExpPercent->addComponent("UIBMFontText"));
    if (expPercentText) {
        // expPercentText->setMaterial("shader/ui.mtl");
        expPercentText->setBMFont("fonts/ink.fnt");
        expPercentText->setSize(36);
        expPercentText->setLineHeight(36);
        expPercentText->setColor(TextColors::Positive);
    }

    // LevelValue - 等级显示(叠加在经验条上，左端较经验条左边缘右移5px)："Lv.X"(en.fnt黑色)
    Boo::Node2D* levelValueNode = new Boo::Node2D("LevelValue");
    levelValueNode->setPosition(-56.5f, 45.0f, 0.0f);
    levelValueNode->setSize(70.0f, 26.0f);
    levelValueNode->setAnchor(0.0f, 0.5f);
    userInfoNode->addChild(levelValueNode);
    Boo::UIBMFontText* levelValueText = dynamic_cast<Boo::UIBMFontText*>(levelValueNode->addComponent("UIBMFontText"));
    if (levelValueText) {
        // levelValueText->setMaterial("shader/ui.mtl");
        levelValueText->setBMFont("fonts/ink.fnt");
        levelValueText->setSize(39);
        levelValueText->setLineHeight(39);
        levelValueText->setColor(TextColors::Normal);
        levelValueText->setText("Lv." + std::to_string(GlobalData::getPlayerLevel() + 1));
    }

    _m_ndLevelValue = levelValueNode;

    // UserInofAvatar - 头像主节点 (x=-117.5, y=0, 不挂渲染组件，由子节点显示)
    Boo::Node2D* avatarNode = new Boo::Node2D("UserInofAvatar");
    avatarNode->setPosition(-122.0f, 14.0f, 0.0f);
    avatarNode->setSize(100.0f, 116.0f);
    avatarNode->setAnchor(0.5f, 0.5f);
    userInfoNode->addChild(avatarNode);
    // avatar - 角色头像(后续按选择的角色显示对应头像，先显示默认图)
    Boo::Node2D* avatarImageNode = new Boo::Node2D("avatar");
    avatarImageNode->setPosition(0.0f, 0.0f, 0.0f);
    avatarImageNode->setSize(85.0f, 85.0f);
    avatarImageNode->setAnchor(0.5f, 0.5f);
    avatarNode->addChild(avatarImageNode);
    Boo::UISprite* avatarImageSprite = dynamic_cast<Boo::UISprite*>(avatarImageNode->addComponent("UISprite"));
    if (avatarImageSprite) {
        // avatarImageSprite->setMaterial("shader/ui.mtl");
        // 头像：按当前绑定角色读Player表icon字段，未配置时显示默认图
        const CombatPlayerConfig* roleConfig = GlobalConfig::getCombatPlayerConfig(GlobalData::playerRoleId);
        if (roleConfig && !roleConfig->icon.empty()) {
            SpriteResource::apply(avatarImageSprite, roleConfig->icon); // icons图集已在启动时预载
        } else {
            avatarImageSprite->setTexture(Boo::AssetBuiltinTexture::Default);
        }
    }
    // border - 头像边框
    Boo::Node2D* avatarBorderNode = new Boo::Node2D("border");
    avatarBorderNode->setPosition(0.0f, 0.0f, 0.0f);
    avatarBorderNode->setSize(120.0f, 120.0f);
    avatarBorderNode->setAnchor(0.5f, 0.5f);
    avatarNode->addChild(avatarBorderNode);
    Boo::UISprite* avatarBorderSprite = dynamic_cast<Boo::UISprite*>(avatarBorderNode->addComponent("UISprite"));
    if (avatarBorderSprite) {
        // avatarBorderSprite->setMaterial("shader/ui.mtl");
        const TitleConfig* title = GlobalConfig::getTitleConfig(GlobalData::getTitleId());
        AvatarFrame::apply(avatarBorderSprite, title ? title->borderRes
            : "images/border/border-atlas.atlas#frame-100.png");
    }

    // 顶部玩家信息区：挂UIButton，点击打开玩家个人信息弹窗(无按压缩放,直接触发事件)
    userInfoNode->addComponent("UIButton");
    Boo::UIButton* userInfoBtn = dynamic_cast<Boo::UIButton*>(userInfoNode->getComponent("UIButton"));
    userInfoBtn->setType(Boo::EUIButtonType::Scale);
    if (userInfoBtn) {
        userInfoBtn->setPressedScale(1.0f, 1.0f, 1.0f);
        userInfoBtn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
            Boo::audioManager->playSound("audios/button.mp3");
            _showPopupUserInfo();
        });
    }

    // 初始化数据显示(经验条按当前经验进度，金币/战力取GameData)
    _refreshExpProgress();
    refreshGold();
    refreshStamina();
    // 地图默认缩放(滑动条初始进度0.5对应1.5倍)
    setMapScale(0.1);
    if (mapScaleSlider) mapScaleSlider->setProgress(0.1);
}

// 创建卷轴按钮：统一底图BtnScroll.png + ink字库竖排两字动态显示
// 文字位置按原图还原：字1中心y54、字2中心y88(图高156中心78)，换算局部坐标上字+24/下字-10
void HomeUI::_createScrollBtn(const std::string& nodeTag, float x, float y,
                              const std::string& chTop, const std::string& chBottom)
{
    Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
    if (!node) return;

    // 按钮挂在UI容器节点下
    Boo::Node2D* uiNode = dynamic_cast<Boo::Node2D*>(_m_ndUIRoot->getChildByName("UI"));
    if (!uiNode) uiNode = _m_ndUIRoot;

    // 按钮节点(54x161卷轴底图，宽高各放大10)
    Boo::Node2D* btnNode = new Boo::Node2D(nodeTag);
    btnNode->setPosition(x, y, 0.0f);
    btnNode->setSize(64.0f, 171.0f);
    btnNode->setAnchor(0.5f, 0.5f);
    uiNode->addChild(btnNode);
    Boo::UISprite* btnSprite = dynamic_cast<Boo::UISprite*>(btnNode->addComponent("UISprite"));
    if (btnSprite) {
        // btnSprite->setMaterial("shader/ui.mtl");
        btnSprite->setAtlasFrame("images/home/home-atlas.atlas", "BtnScroll.png");
    }

    if (nodeTag == "BtnSetting" || nodeTag == "BtnNotice") {
        btnNode->setSize(52, 52);
        if (btnSprite) {
            btnSprite->setSizeMode(Boo::ESizeMode::Custom);
            btnSprite->setAtlasFrame("images/home/home-atlas.atlas",
                nodeTag == "BtnSetting" ? "settings.png" : "notice.png");
        }
        return;
    }
    // 竖排两字：单字节点anchor居中(组件会按实际字形重设节点尺寸)，黑色34号
    const std::string chars[2] = {chTop, chBottom};
    const float charYs[2] = {34.0f, 0.0f};
    for (int i = 0; i < 2; i++) {
        Boo::Node2D* charNode = new Boo::Node2D("Text");
        charNode->setPosition(0.0f, charYs[i], 0.0f);
        charNode->setSize(30.0f, 30.0f);
        charNode->setAnchor(0.5f, 0.5f);
        btnNode->addChild(charNode);
        Boo::UIBMFontText* charText = dynamic_cast<Boo::UIBMFontText*>(charNode->addComponent("UIBMFontText"));
        if (charText) {
            // charText->setMaterial("shader/ui.mtl");
            charText->setBMFont("fonts/ink.fnt");
            charText->setSize(47);
            charText->setLineHeight(47);
            charText->setColor(TextColors::Normal);
            charText->setText(chars[i]);
        }
    }
}

// =========================================================================
// UI数据刷新
// =========================================================================

// 刷新经验条进度(0-1)，同时更新占比文本
void HomeUI::refreshExpBar(float progress)
{
    if (progress < 0.0f) progress = 0.0f;
    if (progress > 1.0f) progress = 1.0f;

    // 经验条宽度随进度变化(总宽216)
    if (_m_ndExpBar) {
        _m_ndExpBar->setSize(216.0f * progress, 12.0f);
    }

    // 占比文本，如"80%"
    Boo::UIBMFontText* percentText = dynamic_cast<Boo::UIBMFontText*>(_m_ndExpPercent ? _m_ndExpPercent->getComponent("UIBMFontText") : nullptr);
    if (percentText) {
        percentText->setText(std::to_string(static_cast<int>(progress * 100.0f + 0.5f)) + "%");
    }
}




// 刷新金币显示
void HomeUI::refreshGold()
{
    Boo::UIBMFontText* goldText = dynamic_cast<Boo::UIBMFontText*>(_m_ndGoldValue ? _m_ndGoldValue->getComponent("UIBMFontText") : nullptr);
    if (goldText) {
        goldText->setText(std::to_string(GlobalData::getPlayerGold()));
    }
    // 金币变化同时影响所有建筑的可升级提示。
    _refreshMapUpgrade();
}

// 刷新体力显示
void HomeUI::refreshStamina()
{
    Boo::UIBMFontText* staminaText = dynamic_cast<Boo::UIBMFontText*>(_m_ndStaminaValue ? _m_ndStaminaValue->getComponent("UIBMFontText") : nullptr);
    if (staminaText) {
        staminaText->setText(std::to_string(GlobalData::getPlayerStamina()));
    }
}

// 刷新挑战按钮上方战力数值显示(基础值叠加所有加成后的最终值)
void HomeUI::_refreshPowerDisplay()
{
    // 只比较局外总战力：基础值和永久加成，不传入任何局内加成。
    const int power = GlobalData::getFinalCombatPower();
    const int before = _m_lastCombatPower;
    _m_lastCombatPower = power;
    lastDisplayedHomePower = power;
    _showPowerEffect(before, power);
    Boo::UIBMFontText* powerText = dynamic_cast<Boo::UIBMFontText*>(_m_ndPowerDisplayValue ? _m_ndPowerDisplayValue->getComponent("UIBMFontText") : nullptr);
    if (powerText) {
        powerText->setText(std::to_string(power));
        // 数值宽度随战力变化，重新布局使标签与数值保持紧挨且组合整体居中
        Boo::Node2D* powerDisplayNode = dynamic_cast<Boo::Node2D*>(_m_ndPowerDisplayValue->getParent());
        Boo::Node2D* labelNode = powerDisplayNode ? dynamic_cast<Boo::Node2D*>(powerDisplayNode->getChildByName("PowerDisplayLabel")) : nullptr;
        _layoutPowerDisplay(labelNode, _m_ndPowerDisplayValue);
    }
}

// 设置地图缩放倍数
void HomeUI::setMapScale(float scale)
{
    HomeMap* map = _getHomeMap();
    if (!map) return;
    Boo::Node2D* mapNode = dynamic_cast<Boo::Node2D*>(map->getNode());
    if (mapNode) {
        float _scale = 1.0f+scale;
        mapNode->setScale(_scale, _scale, 1.0f);
    }
}
