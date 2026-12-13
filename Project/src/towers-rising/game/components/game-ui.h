#pragma once
#include "core/component/component.h"
#include "core/component/component-register.h"
#include "../../global/global-config.h"
#include <string>
#include <vector>
#include <deque>
#include <functional>

namespace Boo { class Node2D; class UIJoystick; class UIBMFontText; class UISprite; }
class UIToast;
class UIPopupReward;

// OnAwake只注册组件；由GameLoad加载完成后调用init创建HUD。
// 选择数据、装备选项、回合和结算状态由GameMgr管理，本组件只负责显示与输入。
class GameUI : public Boo::Component {
public:
    GameUI(std::string name, Boo::Node* node, std::string uuid = "");
    ~GameUI() override;
    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;
    void init();
    void createJoystick();
    void setJoystickEnabled(bool enabled);
    void setJoystickVisible(bool visible);
    Boo::UIJoystick* getJoystick() { return _m_joystick; }
    void showTips(const std::string& text);
    void showReward(const std::vector<RewardItem>& rewards);
    void gameEnd(int result, int unlockedTitleId);
    void showSuccessUI(bool win);
    void showAdditionSelect(const std::vector<int>& optionIds,
        std::function<void(int selectedId)> onConfirm = nullptr);
    bool showBuffSelect(const std::vector<int>& buffIds, int selectedId,
        std::function<void(int selectedId)> onConfirm);
private:
    bool _ensureRewardPopup();
    void _onRewardClosed();
    void _createJoystick();
    void _createHudNodes();
    void _createStatPanel();
    void _updateStatPanel();
    void _updateStatPanelVisibility();
    Boo::Node2D* _m_statPanel = nullptr;
    Boo::Node2D* _m_sideHud = nullptr;
    Boo::Node2D* _m_statToggle = nullptr;
    Boo::Node2D* _m_buffPanel = nullptr;
    Boo::Node2D* _m_buffToggle = nullptr;
    Boo::UIBMFontText* _m_statToggleText = nullptr;
    Boo::UIBMFontText* _m_buffToggleText = nullptr;
    bool _m_statsExpanded = true;
    bool _m_buffsExpanded = true;
    std::vector<int> _m_displayBuffIds;
    std::vector<Boo::Node2D*> _m_buffRows;
    void _createBuffControls();
    void _updateBuffPanel();
    void _layoutSideHud();
    struct StatRow {
        Boo::UIBMFontText* percent = nullptr;
        Boo::UIBMFontText* detail = nullptr;
        Boo::Node2D* fill = nullptr;
        std::string lastPercent, lastDetail;
    };
    std::vector<StatRow> _m_statRows;
    void _updateBuildingWarning(float deltaTime);
    Boo::Node2D* _m_warningHud = nullptr; // 高于属性与Buff面板的警告层
    Boo::Node2D* _warningBanner = nullptr;
    Boo::UISprite* _warningTower = nullptr;
    Boo::UIBMFontText* _warningText = nullptr;
    Boo::UISprite* _warningInk = nullptr;
    Boo::Node2D* _warningSeal = nullptr;
    Boo::Node2D* _warningPointer = nullptr;
    bool _buildingThreatened = false;
    float _warningTime = 0;
    void _updateHudTexts();
    void _setHudTextsVisible(bool visible);
    Boo::Node2D* _m_ndJoystickArea;
    Boo::Node2D* _m_ndJoystick;
    Boo::UIJoystick* _m_joystick;
    bool _m_joystickEnabled;
    bool _m_initialized = false;
    UIToast* _m_toast;
    UIPopupReward* _m_popupReward = nullptr;
    std::deque<std::vector<RewardItem>> _m_rewardQueue;
    int _m_pendingTitleReward = 0;
    bool _m_battleRewardsPending = false;
    Boo::Node2D* _m_ndAvatar;
    Boo::Node2D* _m_combatHud = nullptr;
    Boo::Node2D* _m_stageHud = nullptr;
    Boo::Node2D* _m_pauseIcon = nullptr;
    Boo::Node2D* _m_hpFill = nullptr;
    Boo::UIBMFontText* _m_hpText = nullptr;
    Boo::UIBMFontText* _m_goldText = nullptr;
    Boo::UIBMFontText* _m_powerText = nullptr;
    Boo::UIBMFontText* _m_waveText = nullptr;
    Boo::UIBMFontText* _m_monsterText = nullptr;
    std::vector<Boo::UISprite*> _m_waveMarkers;
    int _m_lastHp = -1;
    int _m_lastMaxHp = -1;
    int _m_lastGold = -1;
    int _m_lastPower = -1;
    int _m_lastWave = -1;
    bool _m_lastWaveCleared = false;
    int _m_lastMonsterCount = -1;
};

REGISTER_COMPONENT(GameUI, "GameUI")
