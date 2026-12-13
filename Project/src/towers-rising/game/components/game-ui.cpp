#include "../../core/avatar-frame.h"
#include "game-mgr.h"
#include "../../global/text-colors.h"
#include "../../core/sprite-resource.h"
#include "game-ui.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include "../../core/components/ui-joystick.h"
#include "../game-entity.h"
#include "game-map.h"
#include "monster/game-monster.h"
#include "build/game-build.h"
#include "player/game-player.h"
#include "ui/game-ui-addition-select.h"
#include "ui/game-ui-buff-select.h"
#include "ui/game-ui-success.h"
#include "ui/game-ui-fail.h"
#include "ui/game-ui-pause.h"
#include "../../common/ui/ui-toast.h"
#include "../../common/ui/ui-popup-reward.h"
#include "../../global/global-config.h"
#include "../../global/global-data.h"
#include <algorithm>
#include <utility>
#include <cmath>
#include <cstdio>
#include "core/font/bmfont-manager.h"

GameUI::GameUI(std::string name, Boo::Node* node, std::string uuid)
		: Boo::Component(name, node, uuid)
		, _m_ndJoystickArea(nullptr)
		, _m_ndJoystick(nullptr)
		, _m_joystick(nullptr)
		, _m_joystickEnabled(false)
		, _m_toast(nullptr)
		, _m_ndAvatar(nullptr)
	{
	}

	GameUI::~GameUI() {}

	void GameUI::OnAwake()
{
    GameEntity::gameUI = this;
}

void GameUI::init()
{
    if (_m_initialized) return;
    _m_initialized = true;
    _createHudNodes();
}

// 显示一条普通提示：首次使用时创建提示节点(懒创建，保证渲染在已有节点之上)
void GameUI::showTips(const std::string& text)
{
	if (!_m_toast) {
		Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
		if (!node) return;
		Boo::Node2D* toastNode = new Boo::Node2D("toast");
		toastNode->setPosition(0.0f, 0.0f, 0.0f);
		toastNode->setSize(720.0f, 1280.0f);
		toastNode->setAnchor(0.5f, 0.5f);
		node->addChild(toastNode);
		auto* toastContent = new Boo::Node2D("ui-toast");
		toastContent->setPosition(0.0f, 0.0f, 0.0f);
		toastContent->setSize(720.0f, 1280.0f);
		toastContent->setAnchor(0.5f, 0.5f);
		toastNode->addChild(toastContent);
		_m_toast = dynamic_cast<UIToast*>(toastContent->addComponent("BattleToast"));
	}
	if (_m_toast) {
		_m_toast->showTips(text);
	}
}

bool GameUI::_ensureRewardPopup()
{
	if (!_m_popupReward) {
		auto* root = dynamic_cast<Boo::Node2D*>(getNode());
		if (!root) return false;
		auto* popup = new Boo::Node2D("Reward");
		popup->setSize(720.0f, 1600.0f);
		popup->setAnchor(0.5f, 0.5f);
		root->addChild(popup);
		_m_popupReward = dynamic_cast<UIPopupReward*>(popup->addComponent("BattleRewardPopup"));
		if (!_m_popupReward) { popup->destroy(); return false; }
		_m_popupReward->init([this]() { _onRewardClosed(); });
	}
    return true;
}

void GameUI::showReward(const std::vector<RewardItem>& rewards)
{
    if (std::none_of(rewards.begin(), rewards.end(), [](const RewardItem& item) {
        return item.id > 0 && item.num > 0;
    }) || !_ensureRewardPopup()) return;
	if (_m_popupReward->isShowing()) {
		_m_rewardQueue.push_back(rewards);
		return;
	}
	_m_popupReward->show(rewards);
}

void GameUI::_onRewardClosed()
{
    if (!_m_rewardQueue.empty()) {
        auto rewards = std::move(_m_rewardQueue.front());
        _m_rewardQueue.pop_front();
        showReward(rewards);
        return;
    }
    constexpr float displaySeconds = 0.0f;
    if (_m_battleRewardsPending) {
        _m_battleRewardsPending = false;
        _m_popupReward->show(GameEntity::rewardItems, displaySeconds);
        return;
    }
    if (_m_pendingTitleReward > 0) {
        const int titleId = _m_pendingTitleReward;
        _m_pendingTitleReward = 0;
        _m_popupReward->show({}, displaySeconds, titleId);
    }
}

void GameUI::OnEnable() {}

void GameUI::Update(float deltaTime)
{
	if (!GameMgr::applyBattleTime(deltaTime)) return;
	if (!_m_initialized) return;
	// 局内信息：波次/怪物数变化时刷新文本
	_updateHudTexts();
	_updateStatPanel();
    _updateBuffPanel();
}

void GameUI::LateUpdate(float deltaTime)
{
    if (_m_statPanel && GameEntity::gameBuild) {
        auto* home = GameEntity::gameBuild->getNode2D();
        if (home && _m_statPanel->getPosition().getX() != (home->getPosition().getX() > 0 ? 265.5f : -265.5f))
            _layoutSideHud();
    }
    _updateStatPanelVisibility();
    if (_warningBanner && GameMgr::applyBattleTime(deltaTime)) _updateBuildingWarning(deltaTime);
}

void GameUI::OnDisable() {}

void GameUI::OnDestroy()
{
	if (GameEntity::gameUI == this) {
		GameEntity::gameUI = nullptr;
	}
}

// 创建虚拟摇杆(由GameMgr调用)：创建后默认禁用输入，过场结束由setJoystickEnabled(true)启用
void GameUI::createJoystick()
{
	if (_m_joystick) return; // 避免重复创建
	_createJoystick();
	_m_joystickEnabled = false;
}

// 摇杆输入开关：禁用时忽略摇杆状态(转发给地图前拦截)
void GameUI::setJoystickEnabled(bool enabled)
{
    _m_joystickEnabled = enabled;
    if (_m_joystick) _m_joystick->setEnabled(enabled);
}

// 摇杆显隐开关：隐藏时触摸区域隐藏(底盘为子节点一并隐藏)
void GameUI::setJoystickVisible(bool visible)
{
	if (_m_ndJoystickArea) {
		_m_ndJoystickArea->setActive(visible);
	}
}


// 对局结束UI处理：
// 1.触发停止移动事件(摇杆归零，玩家切换站立动画)
// 2.禁用摇杆输入与玩家控制(玩家不再可操作)
// 3.隐藏虚拟摇杆
// 4.显示胜败结算，在结算界面上依次展示奖励弹窗
void GameUI::gameEnd(int result, int unlockedTitleId)
{
	// 1. 停止移动：摇杆归零转发给地图(玩家停止移动并播放站立动画)
	GameMap* map = GameEntity::gameMap;
	if (map) {
		map->onJoystickChanged(0.0f, 0.0f);
	}

	// 2. 禁用摇杆输入与玩家控制
	setJoystickEnabled(false);
	GamePlayer* player = GameEntity::gamePlayer;
	if (player) {
		player->setControlEnabled(false);
	}

	// 3. 隐藏虚拟摇杆(触摸区域隐藏，底盘为子节点一并隐藏)
	if (_m_ndJoystickArea) {
		_m_ndJoystickArea->setActive(false);
	}

    if (_m_combatHud) _m_combatHud->setActive(false);
    if (_m_warningHud) _m_warningHud->setActive(false);
    _setHudTextsVisible(false);
    if (map && map->getTopNode()) map->getTopNode()->setActive(false);

    showSuccessUI(result == 1);
    if (!_ensureRewardPopup()) return;
    _m_pendingTitleReward = unlockedTitleId;
    _m_battleRewardsPending = true;
    if (!_m_popupReward->isShowing()) _onRewardClosed();
}

// 创建胜败结算，随后奖励弹窗在同一 UI 根节点下置顶。
void GameUI::showSuccessUI(bool win)
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	Boo::Node2D* successNode = new Boo::Node2D(win ? "SuccessUI" : "FailUI");
	successNode->setPosition(0.0f, 0.0f, 0.0f);
	successNode->setSize(720.0f, 1280.0f);
	successNode->setAnchor(0.5f, 0.5f);
	node->addChild(successNode);

    successNode->addComponent(win ? "GameUISuccess" : "GameUIFail");
}


bool GameUI::showBuffSelect(const std::vector<int>& buffIds, int selectedId,
                            std::function<void(int)> onConfirm)
{
    auto* root = dynamic_cast<Boo::Node2D*>(getNode());
    if (!root) return false;
    auto* selectNode = new Boo::Node2D("game-ui-buff-select");
    selectNode->setSize(720, 1600);
    selectNode->setAnchor(0.5f, 0.5f);
    root->addChild(selectNode);
    selectNode->addComponent("UIInputEventIntercept");
    auto* select = dynamic_cast<UIGameBuffSelect*>(selectNode->addComponent("UIGameBuffSelect"));
    if (!select || !select->start(buffIds, selectedId, [this, onConfirm](int id) {
        _setHudTextsVisible(true);
        if (onConfirm) onConfirm(id);
    })) {
        selectNode->destroy();
        return false;
    }
    _setHudTextsVisible(false);
    return true;
}

// 显示技能/加成卡片选择界面(第二至最后一波前选择，开局Buff使用独立卷轴)：
// 创建全屏选择节点(事件拦截 + UIGameAdditionSelect组件)，
// 选项数据与确认回调由GameMgr传入，UI只创建和展示卡片。
void GameUI::showAdditionSelect(const std::vector<int>& optionIds,
                                 std::function<void(int selectedId)> onConfirm)
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// 加成选择期间隐藏局内HUD文本(关卡/波次/怪物数)，确认后恢复
	_setHudTextsVisible(false);

	Boo::Node2D* selectNode = new Boo::Node2D("AdditionSelectUI");
	selectNode->setPosition(0.0f, 0.0f, 0.0f);
	selectNode->setSize(720.0f, 1280.0f);
	selectNode->setAnchor(0.5f, 0.5f);
	node->addChild(selectNode);

	// 全屏事件拦截，阻止触摸穿透到底层
	selectNode->addComponent("UIInputEventIntercept");
	// 加成选择组件(创建mask/标题/选项卡片/确认按钮)
	UIGameAdditionSelect* select = dynamic_cast<UIGameAdditionSelect*>(
		selectNode->addComponent("UIGameAdditionSelect"));
	if (select) {
		select->setOptions(optionIds);
		// 确认回调：先恢复HUD文本显示，再转发外部回调
		select->setOnConfirm([this, onConfirm](int selectedId) {
			_setHudTextsVisible(true);
			if (onConfirm) onConfirm(selectedId);
		});
	}
}


namespace {
constexpr float kHealthFillWidth = 262.0f;

Boo::Node2D* hudNode(Boo::Node2D* parent, const char* name, float x, float y, float w, float h)
{
    auto* node = new Boo::Node2D(name);
    node->setPosition(x, y, 0);
    node->setSize(w, h);
    node->setAnchor(0.5f, 0.5f);
    parent->addChild(node);
    return node;
}

Boo::UISprite* hudSprite(Boo::Node2D* node, const char* resource)
{
    auto* sprite = static_cast<Boo::UISprite*>(node->addComponent("UISprite"));
    sprite->setSizeMode(Boo::ESizeMode::Custom);
    SpriteResource::apply(sprite, resource);
    return sprite;
}

Boo::UIBMFontText* hudText(Boo::Node2D* parent, const char* name, float x, float y,
    float width, int size, const std::string& value, const char* color = TextColors::Normal)
{
    auto* node = hudNode(parent, name, x, y, width, static_cast<float>(size));
    auto* text = static_cast<Boo::UIBMFontText*>(node->addComponent("UIBMFontText"));
    text->setBMFont("fonts/ink.fnt");
    text->setSize(size);
    text->setLineHeight(size);
    text->setColor(color);
    text->setText(value);
    return text;
}

Boo::UIBMFontText* hudResource(Boo::Node2D* parent, const char* name, float x, const char* label)
{
    auto* panel = hudNode(parent, name, x, 560, 131, 35);
    hudSprite(panel, "images/home/home-atlas.atlas#UserInofPanel.png");
    hudText(panel, "Label", -35, -1, 48, 32, label);
    return hudText(panel, "Value", 21, -1, 76, 32, "", TextColors::Positive);
}

void updateHudValue(Boo::UIBMFontText* text, int& previous, int value)
{
    if (previous == value) return;
    previous = value;
    text->setText(std::to_string(value));
}
}

void GameUI::_createHudNodes()
{
    auto* node = dynamic_cast<Boo::Node2D*>(getNode());
    if (!node) return;

    _m_combatHud = hudNode(node, "CombatHUD", 0, 0, 720, 1280);
    auto* health = hudNode(_m_combatHud, "Health", -102.5f, 599, 268, 26);
    hudSprite(health, "images/game/game-atlas.atlas#hud-health-track.png");
    _m_hpFill = hudNode(health, "Fill", -kHealthFillWidth / 2, 0, kHealthFillWidth, 20);
    _m_hpFill->setAnchor(0, 0.5f);
    hudSprite(_m_hpFill, "images/game/game-atlas.atlas#hud-health-fill.png");
    _m_hpText = hudText(health, "Value", 0, 0, 250, 26, "", TextColors::White);
    _m_goldText = hudResource(_m_combatHud, "Gold", -171, "金币");
    _m_powerText = hudResource(_m_combatHud, "Power", -34, "战力");

    _m_stageHud = hudNode(_m_combatHud, "Stage", 0, 451, 288, 118);
    _m_stageHud->setScale(1.2f, 1.2f, 1.0f);
    hudSprite(_m_stageHud, "images/game/game-atlas.atlas#hud-stage.png");
    hudText(_m_stageHud, "Level", 0, 32, 168, 50,
        "第" + std::to_string(GlobalData::gameLevel + 1) + "关");
    _m_waveText = hudText(_m_stageHud, "Wave", -57, -3, 106, 30, "");
    _m_monsterText = hudText(_m_stageHud, "Remaining", 57, -3, 106, 30, "");

    const auto* map = GameEntity::gameMap;
    const int count = map ? map->getWaveCount() : 0;
    const float spacing = count > 1 ? std::min(44.0f, 220.0f / (count - 1)) : 0.0f;
    const float span = spacing * std::max(0, count - 1);
    if (count > 1) {
        hudSprite(hudNode(_m_stageHud, "WaveLine", 0, -37, span, 2), "images/game/game-atlas.atlas#hud-wave-line.png");
    }
    for (int i = 0; i < count; ++i) {
        const float x = i * spacing - span / 2;
        auto* dot = hudNode(_m_stageHud, "WaveDot", x, -37, 14, 14);
        _m_waveMarkers.push_back(hudSprite(dot, "images/game/game-atlas.atlas#hud-wave-dot.png"));
    }
    _setHudTextsVisible(false);

	// 与Home一致：100x116容器，85x85头像在下，120x120边框在上。
	// 按边框尺寸保留屏幕左侧、顶部各10px的距离。
	_m_ndAvatar = new Boo::Node2D("Avatar");
	_m_ndAvatar->setPosition(-290.0f, 570.0f, 0.0f);
	_m_ndAvatar->setSize(100.0f, 116.0f);
	_m_ndAvatar->setAnchor(0.5f, 0.5f);
	_m_combatHud->addChild(_m_ndAvatar);
	auto* avatarImage = new Boo::Node2D("avatar");
	avatarImage->setPosition(0, 0, 0);
	avatarImage->setSize(85.0f, 85.0f);
	avatarImage->setAnchor(0.5f, 0.5f);
	_m_ndAvatar->addChild(avatarImage);
	Boo::UISprite* avatarSprite = dynamic_cast<Boo::UISprite*>(avatarImage->addComponent("UISprite"));
	if (avatarSprite) {
		avatarSprite->setSizeMode(Boo::ESizeMode::Custom);
		// avatarSprite->setMaterial("shader/ui.mtl");
		const auto* player = GlobalConfig::getCombatPlayerConfig(GlobalData::playerRoleId);
        if (player) {
            SpriteResource::apply(avatarSprite, !player->icon.empty() ? player->icon : Boo::AssetBuiltinTexture::Default);
        }
		else SpriteResource::apply(avatarSprite, Boo::AssetBuiltinTexture::Default);
	}
	auto* border = new Boo::Node2D("border");
	border->setPosition(0, 0, 0);
	border->setSize(120.0f, 120.0f);
	border->setAnchor(0.5f, 0.5f);
	_m_ndAvatar->addChild(border);
	auto* borderSprite = dynamic_cast<Boo::UISprite*>(border->addComponent("UISprite"));
	if (borderSprite) {
		borderSprite->setSizeMode(Boo::ESizeMode::Custom);
		// borderSprite->setMaterial("shader/ui.mtl");
		const TitleConfig* title = GlobalConfig::getTitleConfig(GlobalData::getTitleId());
        AvatarFrame::apply(borderSprite, title ? title->borderRes : "images/border/border-atlas.atlas#frame-100.png");
	}

	_updateHudTexts();
}

void GameUI::_updateBuildingWarning(float deltaTime)
{
    auto* map = GameEntity::gameMap;
    auto* build = GameEntity::gameBuild;
    auto* home = build ? build->getNode2D() : nullptr;
    const auto& fit = Boo::screen->getDesignFitPhysicalMatrix();
    const float halfW = Boo::screen->getPhysicalWidth() / (2.0f * fit.getM0());
    const float halfH = Boo::screen->getPhysicalHeight() / (2.0f * fit.getM5());
    const float zoom = map ? map->getViewZoom() : 1.0f;
    const float homeX = home && map ? home->getPosition().getX() * zoom + map->getOffsetX() : 0;
    const float homeY = home && map ? home->getPosition().getY() * zoom + map->getOffsetY() : 0;
    const bool homeOffscreen = std::abs(homeX) > halfW || std::abs(homeY) > halfH;
    bool threat = false;
    if (GameEntity::canSimulateCombat() && map && home && build->isAlive() && homeOffscreen) {
        for (auto* monster : GameEntity::gameMonsters) {
            if (!monster || !monster->isAlive()) continue;
            auto* actor = monster->getNode2D();
            if (!actor) continue;
            const float dx = actor->getPosition().getX() - home->getPosition().getX();
            const float dy = actor->getPosition().getY() - home->getPosition().getY();
            const float range = GameMonster::kBuildAttackDist + 250.0f;
            if (dx * dx + dy * dy <= range * range) {
                threat = true;
                break;
            }
        }
    }
    if (!threat || !_buildingThreatened) _warningTime = 0;
    _buildingThreatened = threat;
    _warningBanner->setActive(threat);
    if (threat) {
        _warningTime = std::min(0.16f, _warningTime + deltaTime);
        const float open = _warningTime / 0.16f;
        _warningInk->getNode()->setScale(open, 1, 1);
        _warningInk->setAlpha(1);
        _warningTower->setAlpha(open);
        _warningText->setAlpha(open);
    }
    const bool showDirection = threat && halfW > 42 && halfH > 42;
    _warningSeal->setActive(showDirection);
    if (!showDirection) return;
    const float x = homeX;
    const float y = homeY;
    const float edge = std::max(std::abs(x) / (halfW - 42), std::abs(y) / (halfH - 42));
    _warningSeal->setPosition(x / edge, y / edge, 0);
    const float offset = 29.0f / std::max(std::abs(x), std::abs(y));
    _warningPointer->setPosition(x * offset, y * offset, 0);
    _warningPointer->setAngle(std::atan2(y, x) * 57.29578f);
}

void GameUI::_updateHudTexts()
{
    if (!_m_stageHud) return;

    const auto* player = GameEntity::gamePlayer;
    const int maxHp = player ? std::max(0, player->getMaxHp()) : 0;
    const int hp = player ? std::clamp(player->getHp(), 0, maxHp) : 0;
    if (hp != _m_lastHp || maxHp != _m_lastMaxHp) {
        _m_lastHp = hp;
        _m_lastMaxHp = maxHp;
        _m_hpText->setText("生命 " + std::to_string(hp) + "/" + std::to_string(maxHp));
        _m_hpFill->setActive(hp > 0);
        if (maxHp > 0) _m_hpFill->setSize(kHealthFillWidth * hp / maxHp, 20);
    }
    updateHudValue(_m_goldText, _m_lastGold, GlobalData::getPlayerGold());
    updateHudValue(_m_powerText, _m_lastPower, player ? player->getAttack() : GlobalData::getFinalCombatPower());

    const int wave = std::max(1, GameEntity::gameRound);
    const auto* map = GameEntity::gameMap;
    const int remaining = map ? map->getRemainingMonsterCount() : 0;
    const bool waveCleared = GameEntity::gameState == EGameState::WaveClear
        || GameEntity::gameResult == EGameResult::Win;
    if (wave != _m_lastWave || waveCleared != _m_lastWaveCleared) {
        if (wave != _m_lastWave) _m_waveText->setText("第" + std::to_string(wave) + "波");
        _m_lastWave = wave;
        _m_lastWaveCleared = waveCleared;
        for (size_t i = 0; i < _m_waveMarkers.size(); ++i) {
            const int markerWave = static_cast<int>(i) + 1;
            const char* image = "images/game/game-atlas.atlas#hud-wave-dot.png";
            if (markerWave < wave || (markerWave == wave && waveCleared)) {
                image = "images/game/game-atlas.atlas#hud-wave-complete.png";
            } else if (markerWave == wave) {
                image = "images/game/game-atlas.atlas#hud-wave-current.png";
            }
            SpriteResource::apply(_m_waveMarkers[i], image);
        }
    }

    if (remaining != _m_lastMonsterCount) {
        _m_lastMonsterCount = remaining;
        _m_monsterText->setText("剩余" + std::to_string(remaining));
    }
}

void GameUI::_setHudTextsVisible(bool visible)
{
    if (_m_stageHud) _m_stageHud->setActive(visible);
    if (_m_pauseIcon) _m_pauseIcon->setActive(visible);
    if (!visible && _m_sideHud) _m_sideHud->setActive(false);
}

// 创建虚拟摇杆：
// 全屏触摸区域(720x1280)上绑定摇杆组件，任意位置可按下；
// 按下时底盘(ic_direction_panel.png)移动到按下位置，拖动摇杆头(ic_direction_point.png)改变方向；
// 初始位置屏幕中间靠下 (x=0, y=-380)
// 松开后由UIJoystick恢复底盘初始位置并将方向归零。
void GameUI::_createJoystick()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// 全屏触摸区域：接收屏幕任意位置的按下/拖动
	_m_ndJoystickArea = new Boo::Node2D("JoyStickArea");
	_m_ndJoystickArea->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndJoystickArea->setSize(720.0f, 1280.0f);
	_m_ndJoystickArea->setAnchor(0.5f, 0.5f);
	node->addChild(_m_ndJoystickArea);

	// 摇杆底盘：按下时由摇杆组件移动到触摸点
	_m_ndJoystick = new Boo::Node2D("JoyStick");
	_m_ndJoystick->setPosition(0.0f, -380.0f, 0.0f);
	_m_ndJoystick->setSize(200.0f, 200.0f);
	_m_ndJoystick->setAnchor(0.5f, 0.5f);
	_m_ndJoystickArea->addChild(_m_ndJoystick);

	Boo::UISprite* panelSprite = dynamic_cast<Boo::UISprite*>(_m_ndJoystick->addComponent("UISprite"));
	if (panelSprite) {
		// panelSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(panelSprite, "images/game/game-atlas.atlas#ic_direction_panel.png");
	}

	// 摇杆头(底盘子节点)
	Boo::Node2D* knobNode = new Boo::Node2D("JoyStickPoint");
	knobNode->setPosition(0.0f, 0.0f, 0.0f);
	knobNode->setSize(80.0f, 80.0f);
	knobNode->setAnchor(0.5f, 0.5f);
	_m_ndJoystick->addChild(knobNode);

	Boo::UISprite* pointSprite = dynamic_cast<Boo::UISprite*>(knobNode->addComponent("UISprite"));
	if (pointSprite) {
		// pointSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(pointSprite, "images/game/game-atlas.atlas#ic_direction_point.png");
	}

	// 摇杆组件绑定在全屏触摸区域上，并注册状态变化回调(转发给GameMap更新玩家状态)
	_m_joystick = dynamic_cast<Boo::UIJoystick*>(_m_ndJoystickArea->addComponent("UIJoystick"));
	if (_m_joystick) {
		_m_joystick->setBaseNode("JoyStick");
		_m_joystick->setKnobNode("JoyStickPoint");
		_m_joystick->setMaxDistance(80.0f); // 与原200x200底盘的默认半径一致
		_m_joystick->setOnChanged([this](float offsetX, float offsetY) {
			// 输入禁用期间(资源加载/过场动画)忽略摇杆状态
			if (!_m_joystickEnabled || GameEntity::gameState == EGameState::Paused) return;
			GameMap* map = GameEntity::gameMap;
			if (map) {
				map->onJoystickChanged(offsetX, offsetY);
			}
		});
        _m_joystick->setEnabled(_m_joystickEnabled);
	}

	// The pause button must receive touch events before the full-screen joystick.
	_m_pauseIcon = hudNode(node, "Pause", 316, 598, 50, 50);
	hudSprite(_m_pauseIcon, "images/game/game-atlas.atlas#hud-pause.png");
	auto* pauseButton = static_cast<Boo::UIButton*>(_m_pauseIcon->addComponent("BattleButton"));
	pauseButton->setOnClickListener([this, node](Boo::FNodeTouchEvent&) {
		if (!GameEntity::canMovePlayer()) return;
		const auto previousState = GameEntity::gameState;
		auto* popup = hudNode(node, "game-ui-pause", 0, 0, 720, 1600);
		auto* pause = dynamic_cast<GameUIPause*>(popup->addComponent("GameUIPause"));
		if (!pause) {
			popup->destroy();
			return;
		}
		pause->setOnResume([this, previousState] {
			GameEntity::gameState = previousState;
			if (_m_joystick) _m_joystick->release();
			if (auto* map = GameEntity::gameMap) map->onJoystickChanged(0.0f, 0.0f);
		});
		GameEntity::gameState = EGameState::Paused;
		Boo::audioManager->playSound("audios/button.mp3");
	});
    _createStatPanel();
    _createBuffControls();
    _updateStatPanel();
    _updateBuffPanel();
    _layoutSideHud();

    // 警告层在属性/Buff侧栏之后创建，保证提示与方位指示显示在侧栏上方。
    _m_warningHud = hudNode(node, "WarningHUD", 0, 0, 720, 1280);
    _warningBanner = hudNode(_m_warningHud, "BuildingWarning", 0, 346, 360, 46);
    auto* ink = hudNode(_warningBanner, "Ink", -180, 0, 360, 46);
    ink->setAnchor(0, 0.5f);
    _warningInk = hudSprite(ink, "images/game/building-warning.png");
    _warningTower = hudSprite(hudNode(_warningBanner, "Tower", -135, 0, 32, 32),
        "images/game/building-tower.png");
    _warningText = hudText(_warningBanner, "Message", 18, 0, 266, 39,
        "建筑遇袭，速速回防", "#F6E4BF");
    _warningSeal = hudNode(_m_warningHud, "BuildingDirection", 0, 0, 44, 44);
    hudSprite(_warningSeal, "images/game/building-seal.png");
    _warningPointer = hudNode(_warningSeal, "Pointer", 0, 0, 16, 22);
    hudSprite(_warningPointer, "images/game/building-pointer.png");
    _warningSeal->setActive(false);
    _warningBanner->setActive(false);
}

namespace {
struct StatColor { float r, g, b; };
const StatColor kStatColors[] = {
    {164,78,62}, {101,133,104}, {114,141,129}, {158,128,86},
    {125,142,136}, {173,142,81}, {139,120,154}
};
float statLinear(float channel)
{
    const float value = channel / 255.0f;
    return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
}
void statColor(Boo::UISprite* sprite, const StatColor& c)
{
    sprite->setColor(statLinear(c.r), statLinear(c.g), statLinear(c.b), 1);
}
void alignStatText(Boo::UIBMFontText* text, float edge, bool right)
{
    float width = 0, height = 0;
    Boo::BMFontManager::getInstance()->getTextSize(text->getText(), text->getSize(),
        text->getLineHeight(), text->getBMFont(), width, height);
    auto* node = static_cast<Boo::Node2D*>(text->getNode());
    node->setPosition(edge + (right ? -width : width) * 0.5f, node->getPosition().getY(), 0);
}
std::string statNumber(double value)
{
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.1f", value);
    std::string text(buffer);
    if (text.ends_with(".0")) text.resize(text.size() - 2);
    return text;
}
}

void GameUI::_createStatPanel()
{
    // Reference canvas 720x1280, rectangle (12,135)..(176,505).
    _m_sideHud = hudNode(static_cast<Boo::Node2D*>(getNode()), "SideHUD", 0, 0, 720, 1280);
    _m_sideHud->setActive(false);
    auto* panel = hudNode(_m_sideHud, "StatPanel", -265.5f, 319.5f, 165, 371);
    _m_statPanel = panel;
    panel->setActive(false);
    hudSprite(panel, "images/game/game-atlas.atlas#hud-stats-panel.png");
    const char* titles[] = {"战力", "血量", "移速", "攻速", "闪避", "暴击", "射程"};
    for (int i = 0; i < 7; ++i) {
        auto* row = hudNode(panel, "StatRow", 0, 168.5f - i * 51, 165, 51);
        const auto& color = kStatColors[i];
        auto makeText = [&](const char* name, float y, int size, const std::string& value) {
            auto* text = hudText(row, name, 0, y, 142, size, value);
            text->setBMFont("fonts/battle-stats.fnt");
            text->setColor(statLinear(color.r), statLinear(color.g), statLinear(color.b), 1);
            return text;
        };
        auto* title = makeText("Title", 0, 21, titles[i]);
        alignStatText(title, -72.5f, false);
        StatRow data;
        data.percent = makeText("Percent", 0, 21, "");
        data.detail = makeText("Detail", -18, 16, "");
        auto* track = hudNode(row, "Track", -1, -34.5f, 143, 6);
        hudSprite(track, "images/game/game-atlas.atlas#hud-stats-track.png");
        data.fill = hudNode(row, "Fill", -72.5f, -34.5f, 142, 6);
        data.fill->setAnchor(0, 0.5f);
        statColor(hudSprite(data.fill, "images/game/game-atlas.atlas#hud-stats-fill.png"), color);
        _m_statRows.push_back(data);
    }
}

void GameUI::_updateStatPanelVisibility()
{
    if (!_m_sideHud) return;
    const auto* map = GameEntity::gameMap;
    const bool visible = GameEntity::gameState == EGameState::Gaming &&
        map && !map->isJudgmentActive();
    _m_sideHud->setActive(visible);
}

void GameUI::_updateStatPanel()
{
    auto* player = GameEntity::gamePlayer;
    if (!player || _m_statRows.size() != 7) return;
    const auto& stats = player->getBattleStats();
    const double bases[] = {static_cast<double>(GlobalData::getCombatPower()),
        static_cast<double>(GlobalData::getPlayerHp()), static_cast<double>(GlobalData::getMoveSpeed()),
        GlobalData::getAttackCd(), GlobalData::getDodgeRate(), GlobalData::getCritRate(),
        player->getBaseAttackRange()};
    const double values[] = {static_cast<double>(stats.attack), static_cast<double>(stats.maxHp),
        static_cast<double>(stats.moveSpeed), stats.attackCd, stats.dodge, stats.crit, player->getAttackRange()};
    const auto& bonus = stats.bonus;
    const double changes[] = {bonus.attack, bonus.hp, bonus.moveSpeed, bonus.attackSpeed,
        bonus.dodge, bonus.crit, bonus.attackRange};
    for (int i = 0; i < 7; ++i) {
        const double change = changes[i];
        const double percent = std::round(change * 1000) / 10;
        const auto percentage = (percent >= 0 ? "+" : "") + statNumber(percent) + "%";
        const bool probability = i == 4 || i == 5;
        const auto detail = i == 3 ? "基础间隔 " + statNumber(-percent) + "%" :
            statNumber(bases[i] * (probability ? 100 : 1)) + (probability ? "%" : "") +
            " → " + statNumber(values[i] * (probability ? 100 : 1)) + (probability ? "%" : "");
        auto& row = _m_statRows[i];
        if (row.lastPercent == percentage && row.lastDetail == detail) continue;
        row.lastPercent = percentage;
        row.lastDetail = detail;
        row.percent->setText(percentage);
        alignStatText(row.percent, 71.5f, true);
        row.detail->setText(detail);
        // Long values fit inside the same fixed panel without crossing its edge.
        row.detail->setSize(16);
        float width = 0, height = 0;
        Boo::BMFontManager::getInstance()->getTextSize(row.detail->getText(), 16, 16,
            row.detail->getBMFont(), width, height);
        if (width > 142) row.detail->setSize(std::max(8, static_cast<int>(16 * 142 / width)));
        alignStatText(row.detail, -72.5f, false);
        row.fill->setActive(change > 0);
        row.fill->setSize(static_cast<float>(142 * std::clamp(change, 0.0, 1.0)), 6);
    }
}

void GameUI::_createBuffControls()
{
    auto createToggle = [&](const char* name, Boo::UIBMFontText*& label, bool stats) {
        auto* node = hudNode(_m_sideHud, name, -265.5f, 0, 165, 26);
        hudSprite(node, "images/game/game-atlas.atlas#hud-fold-bar.png");
        label = hudText(node, "Label", -10, 0, 132, 15, "", "#ffffff");
        label->setBMFont("fonts/battle-stats.fnt");
        label->setColor(statLinear(111), statLinear(94), statLinear(69), 1);
        auto* chevron = hudNode(node, "Chevron", 55.5f, 0, 9, 7);
        hudSprite(chevron, "images/game/game-atlas.atlas#hud-fold-chevron.png");
        auto* button = static_cast<Boo::UIButton*>(node->addComponent("BattleButton"));
        button->setOnClickListener([this, stats](Boo::FNodeTouchEvent&) {
            Boo::audioManager->playSound("audios/button.mp3");
            if (stats) _m_statsExpanded = !_m_statsExpanded;
            else _m_buffsExpanded = !_m_buffsExpanded;
            _layoutSideHud();
        });
        return node;
    };
    _m_statToggle = createToggle("StatToggle", _m_statToggleText, true);
    _m_buffPanel = hudNode(_m_sideHud, "BuffPanel", -265.5f, 0, 165, 120);
    hudSprite(_m_buffPanel, "images/game/game-atlas.atlas#hud-buffs-two.png");
    for (int i = 0; i < 2; ++i) {
        auto* row = hudNode(_m_buffPanel, "BuffRow", 0, 0, 165, 56);
        auto* icon = hudNode(row, "Icon", -61.5f, 0, 26, 26);
        icon->addComponent("UISprite");
        auto* name = hudText(row, "Name", 0, 0, 122, 21, "");
        auto* source = hudText(row, "Source", 0, -23, 145, 13, "");
        name->setBMFont("fonts/battle-stats.fnt");
        source->setBMFont("fonts/battle-stats.fnt");
        _m_buffRows.push_back(row);
    }
    _m_buffToggle = createToggle("BuffToggle", _m_buffToggleText, false);
}

void GameUI::_updateBuffPanel()
{
    auto* player = GameEntity::gamePlayer;
    if (!_m_buffPanel || !player) return;
    std::vector<int> ids;
    const int selected = player->getBuffId();
    if (GlobalConfig::getBuffConfig(selected)) {
        ids.push_back(selected);
        const auto* weapon = GlobalConfig::getWeaponConfig(player->getWeaponId());
        if (weapon && weapon->buffId != selected && GlobalConfig::getBuffConfig(weapon->buffId)) {
            ids.push_back(weapon->buffId);
        }
    }
    if (ids == _m_displayBuffIds) return;
    _m_displayBuffIds = ids;
    const char* keys[] = {"fire", "earth", "lightning", "metal", "wood", "water", "wind"};
    const int buffIds[] = {kBuffIdBurn,kBuffIdSlow,kBuffIdLightning,kBuffIdCrit,kBuffIdLeech,kBuffIdPurify,kBuffIdWind};
    for (size_t i = 0; i < ids.size(); ++i) {
        const auto* config = GlobalConfig::getBuffConfig(ids[i]);
        auto* row = _m_buffRows[i];
        auto* icon = static_cast<Boo::UISprite*>(row->getChildByName("Icon")->getComponent("UISprite"));
        icon->setSizeMode(Boo::ESizeMode::Custom);
        for (int j = 0; j < 7; ++j) {
            if (ids[i] == buffIds[j]) {
                SpriteResource::apply(icon, std::string("images/icons/icons-atlas.atlas#icon-") + keys[j] + ".png");
                break;
            }
        }
        const auto open = config->name.find('('), close = config->name.find(')', open);
        const auto element = open != std::string::npos && close != std::string::npos
            ? config->name.substr(open + 1, close - open - 1) : "";
        auto* name = static_cast<Boo::UIBMFontText*>(row->getChildByName("Name")->getComponent("UIBMFontText"));
        name->setText(element + " · " + config->name.substr(0, open));
        alignStatText(name, -40.5f, false);
        auto* source = static_cast<Boo::UIBMFontText*>(row->getChildByName("Source")->getComponent("UIBMFontText"));
        source->setText(i == 0 ? "开局赐福 · 常驻" : "武器 · 攻击时15%触发");
        alignStatText(source, -72.5f, false);
        float r,g,b;
        getAttrEffectColor(ids[i],r,g,b);
        name->setColor(statLinear(r*255),statLinear(g*255),statLinear(b*255),1);
        source->setColor(statLinear(r*255),statLinear(g*255),statLinear(b*255),1);
    }
    _layoutSideHud();
}

void GameUI::_layoutSideHud()
{
    if (!_m_statToggle) return;
    auto* home = GameEntity::gameBuild ? GameEntity::gameBuild->getNode2D() : nullptr;
    const float sideX = home && home->getPosition().getX() > 0 ? 265.5f : -265.5f;
    _m_statPanel->setPosition(sideX, 319.5f, 0);
    _m_statPanel->setActive(_m_statsExpanded);
    float top = 505.0f - (_m_statsExpanded ? 371.0f : 0.0f);
    _m_statToggle->setPosition(sideX, top - 13, 0);
    _m_statToggleText->setText(_m_statsExpanded ? "收起加成" : "展开加成");
    _m_statToggle->getChildByName("Chevron")->setEulerAngles(0, 0, _m_statsExpanded ? 0 : 180);
    top -= 37;
    const auto count = _m_displayBuffIds.size();
    _m_buffPanel->setActive(_m_buffsExpanded && count > 0);
    _m_buffToggle->setActive(count > 0);
    for (size_t i = 0; i < _m_buffRows.size(); ++i) _m_buffRows[i]->setActive(i < count);
    if (count == 0) return;
    const float height = count == 1 ? 64 : 120;
    _m_buffPanel->setSize(165, height);
    _m_buffPanel->setPosition(sideX, top - height * 0.5f, 0);
    SpriteResource::apply(static_cast<Boo::UISprite*>(_m_buffPanel->getComponent("UISprite")),
        count == 1 ? "images/game/game-atlas.atlas#hud-buffs-one.png" :
                     "images/game/game-atlas.atlas#hud-buffs-two.png");
    for (size_t i = 0; i < count; ++i) _m_buffRows[i]->setPosition(0, height * 0.5f - 24 - i * 56, 0);
    if (_m_buffsExpanded) top -= height;
    _m_buffToggle->setPosition(sideX, top - 13, 0);
    _m_buffToggleText->setText(_m_buffsExpanded ? "收起Buff" : "展开Buff");
    _m_buffToggle->getChildByName("Chevron")->setEulerAngles(0, 0, _m_buffsExpanded ? 0 : 180);
}
