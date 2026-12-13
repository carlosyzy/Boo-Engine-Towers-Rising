#include "game-mgr.h"
#include "game-ui.h"
#include "game-map.h"
#include "player/game-player.h"
#include "../game-entity.h"
#include "../../common/ui/ui-popup-reward.h"
#include "../../common/ui/ui-toast.h"
#include "../../core/components/ui-frame-animation.h"
#include "../../global/global-config.h"
#include "core/components/ui/ui-button.h"
#include "core/renderer/ui/ui-particle.h"
#include "core/renderer/ui/ui-trail.h"
#include "core/scene/node-2d.h"
#include "log.h"
#include <algorithm>
#include <random>
#include <chrono>
#include "../../global/global-data.h"

namespace {

#ifndef NDEBUG
// 开局 Buff 调试：填入 Buff ID（例如 3002），0 恢复随机。修改后重新编译 Debug。
constexpr int kDebugOpeningBuffId = 0;
#endif

template<class Component>
class BattleTimedComponent final : public Component {
public:
    using Component::Component;

    void Update(float dt) override
    {
        if (GameMgr::applyBattleTime(dt)) Component::Update(dt);
    }

    void LateUpdate(float dt) override
    {
        if (GameMgr::applyBattleTime(dt)) Component::LateUpdate(dt);
    }
};

using BattleFrameAnimation = BattleTimedComponent<UIFrameAnimation>;
using BattleParticle = BattleTimedComponent<Boo::UIParticle>;
using BattleTrail = BattleTimedComponent<Boo::UITrail>;
using BattleButton = BattleTimedComponent<Boo::UIButton>;
using BattleToast = BattleTimedComponent<UIToast>;
using BattleRewardPopup = BattleTimedComponent<UIPopupReward>;

}

REGISTER_COMPONENT(BattleFrameAnimation, "Battle frame animation")
REGISTER_COMPONENT(BattleParticle, "Battle particle")
REGISTER_COMPONENT(BattleTrail, "Battle trail")
REGISTER_COMPONENT(BattleButton, "Battle button")
REGISTER_COMPONENT(BattleToast, "Battle toast")
REGISTER_COMPONENT(BattleRewardPopup, "Battle reward popup")

class GameMgr::CameraUpdate final : public Boo::Component {
public:
    using Boo::Component::Component;
    void OnAwake() override {}
    void OnEnable() override {}
    void Update(float) override {}
    void OnDisable() override {}
    void OnDestroy() override {}

    void LateUpdate(float realDelta) override
    {
        const auto* manager = GameEntity::gameMgr;
        if (auto* map = GameEntity::gameMap; manager && manager->_battleTimeScale > 0.0f && map) {
            map->updateJudgmentCamera(realDelta);
        }
    }
};

GameMgr::GameMgr(std::string name, Boo::Node* node, std::string uuid)
    : Boo::Component(name, node, uuid) {}

bool GameMgr::isSkillAddition(int id)
{
    switch (static_cast<EAdditionId>(id)) {
    case EAdditionId::Split:
    case EAdditionId::Pierce:
    case EAdditionId::Double: return true;
    default: return false;
    }
}

bool GameMgr::isAttributeAddition(int id)
{
    return GlobalConfig::getAdditionConfig(id) != nullptr;
}

std::string GameMgr::additionName(int id) {
    if(isSkillAddition(id)){const auto* c=GlobalConfig::getSkillTableConfig(id);return c?c->name:"";}
    const auto* c=GlobalConfig::getAdditionConfig(id);return c?c->name:"";
}


std::string GameMgr::additionIcon(int id) {
    if(isSkillAddition(id)){const auto* c=GlobalConfig::getSkillTableConfig(id);return c?c->icon:"";}
    const auto* c=GlobalConfig::getAdditionConfig(id);return c?c->icon:"";
}


std::vector<int> GameMgr::rollAdditions(const GamePlayer* player, int wave, std::mt19937& random)
{
    constexpr int recoverHp = static_cast<int>(EAdditionId::RecoverHp);
    const bool guaranteeRecovery = wave == 5 || wave == 9;
    const bool canRecover = !player || (player->isAlive() && player->getHp() < player->getMaxHp());
    std::vector<int> options;
    std::vector<int> attributes;
    for (int id : GlobalConfig::getAllAdditionIds()) {
        if (id != recoverHp || (!guaranteeRecovery && canRecover)) attributes.push_back(id);
    }
    if (guaranteeRecovery) options.push_back(recoverHp);
    std::vector<int> skills;
    for (auto type : {EAdditionId::Split, EAdditionId::Pierce, EAdditionId::Double}) {
        const int id = static_cast<int>(type);
        if (!player || !player->hasSkill(id)) skills.push_back(id);
    }
    const bool offerSkill = !skills.empty() &&
        (wave == 2 || std::bernoulli_distribution(GlobalConfig::rule("skill_probability"))(random));
    if (offerSkill) {
        const int index = std::uniform_int_distribution<int>(0, static_cast<int>(skills.size()) - 1)(random);
        options.push_back(skills[index]);
    }
    std::shuffle(attributes.begin(), attributes.end(), random);
    const auto remainingSlots = 3 - options.size();
    options.insert(options.end(), attributes.begin(), attributes.begin() + remainingSlots);
    std::shuffle(options.begin(), options.end(), random);
    return options;
}

std::vector<int> GameMgr::rollAdditionIcons(int targetId, std::mt19937& random)
{
    if (isSkillAddition(targetId)) return {static_cast<int>(EAdditionId::Split),
        static_cast<int>(EAdditionId::Pierce), static_cast<int>(EAdditionId::Double)};
    if (!isAttributeAddition(targetId)) return {};
    std::vector<int> candidates;
    for (int id : GlobalConfig::getAllAdditionIds())
        if (id != targetId) candidates.push_back(id);
    std::shuffle(candidates.begin(), candidates.end(), random);
    candidates.resize(2);
    candidates.push_back(targetId);
    std::shuffle(candidates.begin(), candidates.end(), random);
    return candidates;
}

RewardItem GameMgr::rollExtraReward(long long totalKills, std::mt19937& random)
{
    if (totalKills <= 0 || totalKills % static_cast<int>(GlobalConfig::rule("kills_per_drop")) != 0) return {};
    if (!std::bernoulli_distribution(GlobalConfig::rule("drop_probability"))(random)) return {};
    const int category = std::uniform_int_distribution<int>(0, 2)(random);
    if (category == 1) return {static_cast<int>(EBaseRewardId::WeaponF), static_cast<int>(GlobalConfig::rule("drop_quantity"))};
    if (category == 2) return {static_cast<int>(EBaseRewardId::Stamina), static_cast<int>(GlobalConfig::rule("drop_quantity"))};

    std::vector<int> candidates;
    for (int id : roleIds) {
        if (GlobalConfig::getCombatPlayerConfig(id) &&
            std::find(candidates.begin(), candidates.end(), id) == candidates.end())
            candidates.push_back(id);
    }
    // Empty/invalid manual list disables the role outcome without rerolling the category.
    if (candidates.empty()) return {};
    const int index = std::uniform_int_distribution<int>(0, static_cast<int>(candidates.size()) - 1)(random);
    return {candidates[index], static_cast<int>(GlobalConfig::rule("drop_quantity"))};
}

RewardItem GameMgr::rollExtraReward(long long totalKills)
{
    static std::mt19937 random(std::random_device{}());
    return rollExtraReward(totalKills, random);
}

void GameMgr::OnAwake()
{
    GameEntity::gameMgr = this;

    constexpr auto cameraUpdateType = "GameMgrCameraUpdate";
    static const bool registered = Boo::ComponentFactory::getInstance().registerComponent<CameraUpdate>(cameraUpdateType);
    if (!registered) return;

    // Run camera follow after the map and UI subtrees, using real frame time.
    auto* cameraUpdate = new Boo::Node2D("BattleCameraUpdate");
    getNode()->addChild(cameraUpdate);
    cameraUpdate->addComponent(cameraUpdateType);
}

void GameMgr::_refreshBattleTimeScale()
{
    if (GameEntity::gameState == EGameState::Paused) {
        _battleTimeScale = 0.0f;
        return;
    }
    const auto* map = GameEntity::gameMap;
    _battleTimeScale = map && map->isJudgmentSlow() ? 0.17f : 1.0f;
}

bool GameMgr::applyBattleTime(float& deltaTime)
{
    const auto* manager = GameEntity::gameMgr;
    if (!manager) return true;
    if (manager->_battleTimeScale == 0.0f) return false;
    deltaTime *= manager->_battleTimeScale;
    return true;
}

void GameMgr::OnDestroy()
{
    if (GameEntity::gameMgr == this) GameEntity::gameMgr = nullptr;
}

void GameMgr::startGame()
{
    if (_started || GameEntity::gameState != EGameState::Enter) return;
    _started = true;
    GameEntity::clearResult();
    _battleLevel=GlobalData::gameLevel;
    static std::mt19937 idRandom(std::random_device{}());
    _battleId=std::to_string(std::chrono::system_clock::now().time_since_epoch().count())+"-"+std::to_string(idRandom());
    GameEntity::gameState = EGameState::Gaming;
    GameEntity::gameRound = 1;
    if (auto* ui = GameEntity::gameUI) ui->createJoystick();
    _showAdditionSelect();
}

void GameMgr::_showAdditionSelect()
{
    auto* ui = GameEntity::gameUI;
    auto* map = GameEntity::gameMap;
    if (!ui || !map || _selecting) return;
    const bool isAddition = GameEntity::gameRound >= 2;
    static std::mt19937 random(std::random_device{}());
    std::vector<int> options = isAddition ? rollAdditions(GameEntity::gamePlayer, GameEntity::gameRound, random)
                                        : GlobalConfig::getAllBuffIds();
    _selecting = true;
    GameEntity::gameState=isAddition?EGameState::ChoosingAddition:EGameState::OpeningBuff;
    map->onJoystickChanged(0, 0);
    ui->setJoystickEnabled(false);
    ui->setJoystickVisible(false);
    if (auto* player = GameEntity::gamePlayer) player->setControlEnabled(false);

    if (!isAddition) std::shuffle(options.begin(), options.end(), random);
    const int selectionRound = GameEntity::gameRound;
    auto onConfirm = [this, isAddition, options, selectionRound](int selectedId) {
        if (!_selecting || GameEntity::gameState != (isAddition?EGameState::ChoosingAddition:EGameState::OpeningBuff)) return;
        if (GameEntity::gameRound != selectionRound ||
            std::find(options.begin(), options.end(), selectedId) == options.end()) return;
        auto* player = GameEntity::gamePlayer;
        if (!player) return;
        if (isAddition) {
            if (!player->applyAddition(selectedId)) return;
        } else {
            if (!GlobalConfig::getBuffConfig(selectedId)) return;
            player->activateBuff(selectedId);
        }
        _selecting = false;
        player->setControlEnabled(true);
        if (auto* ui = GameEntity::gameUI) {
            ui->setJoystickEnabled(true);
            ui->setJoystickVisible(true);
        }
        _onAdditionSelected();
    };
    if (isAddition) {
        ui->showAdditionSelect(options, onConfirm);
    } else {
        // Select uniformly once, independently of frame rate and reel animation.
        if (options.empty()) {
            LOGE("[TowersRising:GameMgr]::no Buff configured for opening reel");
            finishGame(false);
            return;
        }
        std::uniform_int_distribution<size_t> pick(0, options.size() - 1);
        int selectedId = options[pick(random)];
#ifndef NDEBUG
        if constexpr (kDebugOpeningBuffId != 0) {
            if (std::find(options.begin(), options.end(), kDebugOpeningBuffId) != options.end()) {
                selectedId = kDebugOpeningBuffId;
            } else {
                LOGW("[TowersRising:GameMgr]::debug opening Buff ID %d is not configured; using random Buff", kDebugOpeningBuffId);
            }
        }
#endif
        if (!ui->showBuffSelect(options, selectedId, onConfirm)) {
            LOGE("[TowersRising:GameMgr]::failed to create opening Buff reel");
            finishGame(false);
        }
    }
}

void GameMgr::_onAdditionSelected()
{
    _waveClearTimer = 0;
    _waveClearHandled = false;
    _expFlyTriggered = false;
    GameEntity::gameState=EGameState::Gaming;
    if (auto* map = GameEntity::gameMap) map->startWave(GameEntity::gameRound - 1);
}

void GameMgr::finishGame(bool win)
{
    if (!_started || GameEntity::gameState == EGameState::Result || GameEntity::gameState == EGameState::None) return;
    auto& report = GameEntity::battleReport;
    report.level = _battleLevel + 1;
    if (auto* player = GameEntity::gamePlayer) report.player = player->getBattleStats();
    GameEntity::gameState=EGameState::Result;
    GameEntity::gameResult=win?EGameResult::Win:EGameResult::Lose;
    const auto* config=win?GlobalConfig::getLevelConfig(_battleLevel):nullptr;
    GameEntity::rewardExp=config?GlobalData::getBattleExpReward(_battleLevel):0;
    GameEntity::rewardPower=config?config->rewardPower:0;
    GameEntity::rewardGold=config?config->rewardGold:0;
    if (GlobalData::settleBattle(_battleId, _battleLevel, win, _unlockedTitleId)) {
        for (const auto& reward : std::vector<RewardItem>{
            {static_cast<int>(EBaseRewardId::Exp),GameEntity::rewardExp},
            {static_cast<int>(EBaseRewardId::Gold),GameEntity::rewardGold},
            {static_cast<int>(EBaseRewardId::CombatPower),GameEntity::rewardPower}}) {
            _recordReward(reward);
        }
    }
    _selecting = false;
    _resultPending = true;
    if (auto* map = GameEntity::gameMap) {
        map->onJoystickChanged(0, 0);
        map->flyAllExpBalls();
    }
    if (auto* player = GameEntity::gamePlayer) player->setControlEnabled(false);
    if (auto* ui = GameEntity::gameUI) {
        ui->setJoystickEnabled(false);
        ui->setJoystickVisible(false);
    }
}

void GameMgr::Update(float deltaTime)
{
    _refreshBattleTimeScale();
    if (_battleTimeScale == 0.0f) return;
    deltaTime *= _battleTimeScale;
    if (!_started) return;
    if (_resultPending) {
        auto* map = GameEntity::gameMap;
        if (map && map->hasExpBalls()) return;
        _resultPending = false;
        if (auto* ui = GameEntity::gameUI)
            ui->gameEnd(GameEntity::gameResult == EGameResult::Win ? 1 : 0, _unlockedTitleId);
        return;
    }
    if (!_selecting) _updateGameResult(deltaTime);
}

void GameMgr::LateUpdate(float)
{
    _refreshBattleTimeScale();
}

void GameMgr::_updateGameResult(float deltaTime)
{
    if (GameEntity::gameState != EGameState::Gaming && GameEntity::gameState != EGameState::WaveClear) return;
    auto* map = GameEntity::gameMap;
    if (!map || !map->isWaveSpawnFinished() || !GameEntity::gameMonsters.empty()) {
        _waveClearTimer = 0;
        _waveClearHandled = false;
        _expFlyTriggered = false;
        return;
    }
    if (_waveClearHandled || map->isJudgmentActive()) return;
    GameEntity::gameState=EGameState::WaveClear;
    _waveClearTimer += deltaTime;
    if (!_expFlyTriggered && _waveClearTimer >= GlobalConfig::rule("pickup_delay")) {
        _expFlyTriggered = true;
        map->flyAllExpBalls();
    }
    if (_waveClearTimer < GlobalConfig::rule("wave_clear_delay") || map->hasExpBalls()) return;
    _waveClearHandled = true;
    if (map->getWaveCount() <= GameEntity::gameRound) {
        finishGame(true);
        return;
    }
    ++GameEntity::gameRound;
    _showAdditionSelect(); // Every remaining wave has one mixed skill/attribute selection.
}

unsigned GameMgr::registerPickupReward(const RewardItem& reward) {
    if(reward.num<=0 || !GlobalConfig::getBaseRewardConfig(reward.id)) return 0;
    const unsigned token=++_nextPickup;_pickupRewards.emplace(token,reward);return token;
}
bool GameMgr::collectPickupReward(unsigned token) {
    const auto it=_pickupRewards.find(token);
    if(it==_pickupRewards.end()) return false;
    const auto reward=it->second;
    _pickupRewards.erase(it); // 消费凭据，重复动画回调不会重复发奖。
    if (!GlobalData::grantReward(reward)) return false;
    _recordReward(reward);
    return true;
}

void GameMgr::_recordReward(const RewardItem& reward)
{
    if(reward.num<=0) return;
    auto found=std::find_if(GameEntity::rewardItems.begin(),GameEntity::rewardItems.end(),
        [&reward](const auto& item){return item.id==reward.id;});
    if(found==GameEntity::rewardItems.end()) GameEntity::rewardItems.push_back(reward);
    else found->num+=reward.num;
}
