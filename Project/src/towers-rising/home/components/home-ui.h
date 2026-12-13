#include "../../global/global-data.h"
#ifndef HOME_UI_H
#define HOME_UI_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <cstdint>
#include <functional>
#include <vector>
#include <deque>
#include "../../global/global-config.h"

namespace Boo {
    class Node;
    class Node2D;
}

class HomeMap;
class EffectUpgradePower;
class PopupNotice;
class PopupSetting;
class PopupUserInfo;
class PopupRole;
class PopupTask;
class PopupSignIn;
class PopupWeapon;
class PopupTitle;
class PopupElementMsg;
class PopupElementUpgrade;
class UIToast;
class UIPopupReward;
namespace Boo
{
    class UIListView;
}

class HomeUI : public Boo::Component {
public:
    HomeUI(std::string name, Boo::Node* node, std::string uuid = "");
    ~HomeUI() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

  

    // 元素升级完成通知(升级弹窗校验金币后调用)
    // 扣除金币、升级实际等级、刷新UI并播放升级特效
    void onElementUpgraded(const std::string& name, int fromLevel, int toLevel, int cost);

    // UI数据刷新
    void refreshExpBar(float progress);    // 刷新经验条进度(0-1，同时更新占比文本)
    void refreshGold();                    // 刷新金币显示(取GameData::getPlayerGold())
    void refreshStamina();                 // 刷新体力显示(取GameData::getPlayerStamina())
    void refreshCombatPower();             // 刷新战力显示(取GameData::getCombatPower())
    void setMapScale(float scale);         // 设置地图缩放倍数

    // 显示一条普通提示(转发给UIToast组件，1秒后自动消失)
    void showTips(const std::string& text);
    // 奖励展示入口：弹窗按需创建并复用，多批次按顺序排队；不负责入账。
    void showReward(const std::vector<RewardItem>& rewards);
    // 签到、任务的基础奖励入账，刷新主页并排队展示。
    void grantRewards(const std::vector<RewardItem>& rewards);

private:
    void _showGrantedRewards(const std::vector<RewardItem>& rewards);
    void _onRewardClosed(); // init关闭监听：从队列取出下一批并显示
    void _createUILayers();
    void _bringPopupToFront(Boo::Component* popup);
    void _createUIElements();
    // 创建卷轴按钮(统一底图BtnScroll.png + 竖排两字ink字库动态显示)
    void _createScrollBtn(const std::string& nodeTag, float x, float y,
                          const std::string& chTop, const std::string& chBottom);
    // 创建主页调试用列表(绑定UIListView组件，验证布局/回调，后续接真实数据后可删)
    void _createDebugListView();
    void _refreshMapLevels();
    // 根据玩家金币刷新地图元素升级图标显示(初始化后及金币变化时调用)
    void _refreshMapUpgrade();
    // 对局奖励结算：胜利时应用GameEntity奖励到GameData，战力特效+逐级弹升级UI
    // 经验满足当前等级升级所需则连续升级(数据立即入账，逐级弹升级UI展示)
    void _tryPlayerLevelUp();
    // 展示下一级升级UI：全屏节点+EffectUpgradeUser，可立即关闭并回调继续
    void _showNextUserUpgrade();
    // 单级升级UI展示完毕：刷新该级奖励显示，继续下一级
    void _onUserUpgradeShown(int level, int powerBefore, int powerAfter);
    // 战力变化特效：复用预创建的EffectUpgradePower组件(默认隐藏，show显示，播完自动隐藏)
    void _showPowerEffect(int before, int after);
    // 应用元素升级奖励(fromLevel为升级前等级)：宅院含金币，元素含经验/战力，经验满则升级
    // 按玩家当前经验与升级所需经验刷新经验条进度
    void _refreshExpProgress();
    // 刷新挑战按钮上方战力数值显示(取GameData::getCombatPower())
    void _refreshPowerDisplay();
    HomeMap* _getHomeMap();                             // 获取HomeMap组件
    void _onPlateClick(const std::string& name);        // 铭牌点击：可升级且金币满足弹升级弹窗，否则弹详情弹窗
    void _onCoinClick(const std::string& name);         // 金币气泡点击：领取产出金币入账并刷新
    int _getElementUpgradeCost(const std::string& name);// 获取元素当前等级升级消耗金币(不可升级/无配置返回-1)
    bool _isHomeUpgradeable();                          // 宅院是否可升级(未满级+玩家等级达标)
    bool _isElementUpgradeable(const std::string& name);// 元素是否可升级(未满级+宅院等级达到建筑表门槛)
    Boo::Node2D* _createPopupNode(const std::string& name); // 创建弹窗根节点(720x1600全屏居中)
    void _showPopupElementMsg(const std::string& name); // 显示元素信息弹窗(不存在则创建,存在直接show)
    void _showPopupElementUpgrade(const std::string& name, int cost); // 显示元素升级弹窗(同上)
    void _showPopupNotice();   // 显示公告弹窗(同上)
    void _showPopupSetting();  // 显示设置弹窗(同上)
    void _showPopupUserInfo(); // 显示玩家个人信息弹窗(同上)
    void _showPopupRole();     // 显示角色弹窗(同上)
    void _refreshAvatar();     // 刷新顶部用户信息区头像(取当前绑定角色icon,角色弹窗使用角色后调用)
    void _showPopupTask();     // 显示任务弹窗(同上)
    void _showPopupSignIn();   // 显示签到弹窗(同上)
    void _showPopupWeapon();   // 显示武器弹窗(同上；装备后刷新加成与战力显示)
    void _showPopupTitle();    // 显示称号弹窗(同上；装备后刷新头像边框)
    void _refreshTitleBorder();// 刷新顶部用户信息区头像边框(取当前称号边框,称号弹窗装备后调用)
    void _refreshSigninReddot(); // 刷新签到入口红点(跨天可领显示；第8天跨天则重置为新一轮第1天)
    void _refreshTaskReddot();  // 刷新任务入口红点(任一任务当前档次可领取时显示)
    void _playUpgradeEffect(const std::string& name, std::function<void()> middleCall = nullptr);  // 在元素位置播放升级特效帧动画(播放到一半触发middleCall，完毕自动销毁)
    std::string _getElementTitle(const std::string& name);              // 元素名对应标题
    std::string _getElementDesc(const std::string& name);              // 元素名称对应描述

    uint64_t _m_plateClickEventId;  // 铭牌点击事件监听ID
    uint64_t _m_coinClickEventId;   // 金币气泡点击事件监听ID

    // 待展示的玩家升级队列(升级数据已入账，等待逐级弹UI展示)
    using UserUpgradePending = UserUpgrade;
    std::vector<UserUpgradePending> _m_pendingUserLevels;  // 待展示升级队列
    bool _m_userUpgrading;                                  // 升级UI展示中

    // 固定渲染及触摸顺序：主要UI < 弹窗 < 升级提示 < 信息提示。
    Boo::Node2D* _m_ndUIRoot = nullptr;
    Boo::Node2D* _m_ndPopup = nullptr;
    Boo::Node2D* _m_ndTips = nullptr;
    Boo::Node2D* _m_ndToast = nullptr;

    // 挑战按钮(UIButton组件)点击切换game场景
    Boo::Node2D* _m_ndBtnChallenge; // 挑战按钮节点

    // 用户信息UI节点
    Boo::Node2D* _m_ndExpBar;       // 经验条
    Boo::Node2D* _m_ndExpPercent;   // 经验占比文本
    Boo::Node2D* _m_ndLevelValue = nullptr; // 玩家等级文本
    Boo::Node2D* _m_ndGoldValue;    // 金币数值文本
    Boo::Node2D* _m_ndStaminaValue; // 体力数值文本
    Boo::Node2D* _m_ndPowerValue;   // 战力数值文本
    Boo::Node2D* _m_ndPowerDisplayValue; // 挑战按钮上方战力数值文本
    Boo::Node2D* _m_ndSigninReddot;      // 签到入口红点(跨天可领时显示)
    Boo::Node2D* _m_ndTaskReddot;        // 任务入口红点(有可领取任务时显示)

    EffectUpgradePower* _m_effectPower; // 战力变化特效组件(预创建复用，默认隐藏)
    int _m_lastCombatPower = 0;
    Boo::Node2D* _m_roleReddot = nullptr;
    Boo::Node2D* _m_weaponReddot = nullptr;
    void _refreshUnlockReddots();

    // 弹窗组件(创建一次复用：显示时不存在则创建后show，已存在直接show；hide后节点隐藏)
    PopupNotice* _m_popupNotice;
    PopupSetting* _m_popupSetting;
    PopupUserInfo* _m_popupUserInfo;
    PopupRole* _m_popupRole;
    PopupTask* _m_popupTask;
    PopupSignIn* _m_popupSignIn;
    PopupWeapon* _m_popupWeapon;
    PopupTitle* _m_popupTitle;
    PopupElementMsg* _m_popupElementMsg;
    PopupElementUpgrade* _m_popupElementUpgrade;
    UIToast* _m_toast;                    // 普通提示组件(常显，showTips转发)
    UIPopupReward* _m_popupReward = nullptr;
    std::deque<std::vector<RewardItem>> _m_rewardQueue; // 由所属UI保存等待显示的奖励批次
};

REGISTER_COMPONENT(HomeUI, "HomeUI")

#endif // HOME_UI_H
