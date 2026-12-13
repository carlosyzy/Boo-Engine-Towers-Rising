#pragma once
#include "core/component/component.h"
#include "core/component/component-register.h"
#include "../../global/global-config.h"
#include <random>
#include <unordered_map>

class GamePlayer;

class GameMgr : public Boo::Component {
public:
    GameMgr(std::string name, Boo::Node* node, std::string uuid = "");
    void OnAwake() override;
    void OnEnable() override {}
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override {}
    void OnDestroy() override;
    // Apply the current battle phase's time scale and return false when paused.
    static bool applyBattleTime(float& deltaTime);

    // 由GameLoad在镜头到达玩家后调用；创建摇杆并进入第一回合选择。
    void startGame();
    // 建筑死亡或全部波次结束统一由此结算。
    void finishGame(bool win);
    // 可手动编辑：允许掉落的角色碎片奖励，使用EBaseRewardId定义。
    inline static const std::vector<int> roleIds = {
        static_cast<int>(EBaseRewardId::RoleF_1002),
        static_cast<int>(EBaseRewardId::RoleF_1003),
    };
    static RewardItem rollExtraReward(long long totalKills);
    static RewardItem rollExtraReward(long long totalKills, std::mt19937& random);
    unsigned registerPickupReward(const RewardItem& reward);
    bool collectPickupReward(unsigned token);
    static bool isSkillAddition(int id);
    static bool isAttributeAddition(int id);
    static std::string additionName(int id);
    static std::string additionIcon(int id);
    static std::vector<int> rollAdditions(const GamePlayer* player, int wave, std::mt19937& random);
    static std::vector<int> rollAdditionIcons(int targetId, std::mt19937& random);
private:
    class CameraUpdate;
    void _refreshBattleTimeScale();
    float _battleTimeScale = 1.0f;

    void _recordReward(const RewardItem& reward);



    void _showAdditionSelect();
    void _onAdditionSelected();
    void _updateGameResult(float deltaTime);


    float _waveClearTimer = 0;
    bool _waveClearHandled = false;
    bool _expFlyTriggered = false;
    std::string _battleId;
    int _battleLevel = 0;
    int _unlockedTitleId = 0;
    unsigned _nextPickup = 0;
    std::unordered_map<unsigned,RewardItem> _pickupRewards;
    bool _started = false;
    bool _selecting = false;
    bool _resultPending = false;
};

REGISTER_COMPONENT(GameMgr, "GameMgr")
