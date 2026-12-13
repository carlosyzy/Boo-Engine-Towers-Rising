#include "game-load.h"
#include "../../core/sprite-resource.h"
#include "../../global/global-config.h"
#include "../../global/global-data.h"
#include "../../load/components/load-ui.h"
#include "../game-2d.h"
#include "../game-entity.h"
#include "boo.h"
#include "core/asset/asset-manager.h"
#include "core/scene/node-2d.h"
#include "game-map.h"
#include "game-mgr.h"
#include "game-ui.h"
#include "log.h"
#include <algorithm>
#include <set>


GameLoad::GameLoad(std::string name, Boo::Node *node, std::string uuid)
    : Boo::Component(name, node, uuid) {}

void GameLoad::OnAwake() {
  GameEntity::gameLoad = this;
  GameEntity::gameState = EGameState::Loading;
  _ui = dynamic_cast<LoadUI *>(getNode()->addComponent("LoadUI"));
  _ui->setBackground("images/game/loadBg.png");
  _ui->setRetryCallback([this]() { _retry(); });
}

void GameLoad::Update(float deltaTime) {
  if (!GameMgr::applyBattleTime(deltaTime))
    return;
  if (_firstFrame) {
    _firstFrame = false;
    return;
  }
  if (_state == State::Waiting) {
    _elapsed += deltaTime;
    if (_elapsed >= 0.1f)
      _startLoading();
  } else if (_state == State::Loading && !_batchPending) {
    _loadNextBatch();
  } else if (_state == State::Ready) {
    _elapsed += deltaTime;
    if (_elapsed >= 0.15f)
      _initializeScene();
  }
}

void GameLoad::_startLoading() {
  // 显示加载页后才解析配置与收集资源，资源全部限定在本局及可能选中的技能。
  if (!GlobalConfig::loadConfig("configs/game-config.json") ||
      !GlobalConfig::loadLevelData("configs/level-data.json") ||
      GlobalData::gameLevel < 0 ||
      GlobalData::gameLevel >= GlobalConfig::getLevelDataCount()) {
    _fail();
    return;
  }
  _paths.clear();
  _loaded = 0;
  if (!_collectResourcePaths(_paths)) {
    _paths.clear();
    _fail();
    return;
  }
  _state = State::Loading;
  _ui->setProgress(0, int(_paths.size()));
  LOGI("[TowersRising:GameLoad]::collected %d battle resources",
       int(_paths.size()));
}

void GameLoad::_loadNextBatch() {
  if (_loaded == _paths.size()) {
    _ui->setProgress(int(_loaded), int(_paths.size()));
    _state = State::Ready;
    _elapsed = 0;
    return;
  }
  const size_t end = std::min(_loaded + 2, _paths.size());
  const std::vector<std::string> batch(_paths.begin() + _loaded,
                                       _paths.begin() + end);
  _batchPending = true;
  _taskId = Boo::assetManager->asyncLoadAssets(
      batch, [this, batch](std::vector<Boo::Asset *> assets) {
        _batchPending = false;
        _taskId = -1;
        bool failed = assets.size() != batch.size();
        if (failed) {
          LOGE("[TowersRising:GameLoad]::Expected %zu resources in batch, "
               "received %zu",
               batch.size(), assets.size());
        }
        for (const auto &path : batch) {
          if (!Boo::assetManager->getAsset(path)) {
            LOGE("[TowersRising:GameLoad]::failed to load %s", path.c_str());
            failed = true;
          }
        }
        if (failed) {
          _fail();
          return;
        }
        _loaded += batch.size();
        _ui->setProgress(int(_loaded), int(_paths.size()));
      });
}

void GameLoad::_initializeScene() {
  auto *map = GameEntity::gameMap;
  auto *ui = GameEntity::gameUI;
  auto *mgr = GameEntity::gameMgr;
  if (!map || !ui || !mgr) {
    LOGE("[TowersRising:GameLoad]::Battle scene incomplete (map=%s, ui=%s, "
         "manager=%s)",
         map ? "ready" : "missing", ui ? "ready" : "missing",
         mgr ? "ready" : "missing");
    _fail();
    return;
  }
  // 初始化在Update中完成，资源回调不修改地图/UI结构。
  map->init();
  map->setOffset(0, 0);
  ui->init();
  if (auto *root = getNode()->getParent()) {
    if (auto *game = dynamic_cast<Game2D *>(root->getComponent("Game2D")))
      game->initBgAudio();
  }
  _state = State::Entering;
  GameEntity::gameState = EGameState::Enter;
  // 隐藏整个加载层，连同重试按钮一起禁用，避免挡住后续游戏输入。
  // 组件仍存活，镜头完成时可调用回调。
  getNode()->setActive(false);
  map->enterGame(2.0f, [this]() {
    if (_state != State::Entering)
      return;
    _state = State::Finished;
    if (auto *mgr = GameEntity::gameMgr)
      mgr->startGame();
  });
}

void GameLoad::_fail() {
  _state = State::Failed;
  _ui->showFailure();
}

void GameLoad::_retry() {
  if (_state != State::Failed)
    return;
  if (_paths.empty()) {
    _elapsed = 0;
    _state = State::Waiting;
  } else {
    _state = State::Loading;
  }
  _ui->setProgress(int(_loaded), int(_paths.size()));
}

void GameLoad::OnDestroy() {
  if (_taskId >= 0)
    Boo::assetManager->removeAsyncLoadCall(_taskId);
  _taskId = -1;
  if (GameEntity::gameLoad == this)
    GameEntity::gameLoad = nullptr;
}

bool GameLoad::_collectResourcePaths(std::vector<std::string> &paths) {
  // 1. 玩家序列帧：待机 + 行走
  const CombatPlayerConfig *playerConfig =
      GlobalConfig::getCombatPlayerConfig(GlobalData::playerRoleId);
  if (!playerConfig ||
      !GlobalConfig::getWeaponConfig(GlobalData::playerWeaponId)) {
    LOGE("[TowersRising:GameLoad]::Invalid battle configuration (player=%d, "
         "weapon=%d)",
         GlobalData::playerRoleId, GlobalData::playerWeaponId);
    return false;
  }
  if (playerConfig) {
    _addFrameList(paths, playerConfig->frameIdleRes,
                  playerConfig->frameIdleNum);
    _addFrameList(paths, playerConfig->frameWalkRes,
                  playerConfig->frameWalkNum);
  }

  // 2. 主屋图片：与home等级对应
  paths.push_back("images/element/Main" +
                  std::to_string(GlobalData::getElementLevel("Home")) + ".png");

  // 关卡数据：背景图 + 波次怪物构成
  const LevelData &level = GlobalConfig::getLevelData(GlobalData::gameLevel);

  // 3. 当前关卡背景图
  if (!level.bgImg.empty()) {
    paths.push_back("images/game/" + level.bgImg);
  }

  // 预加载当关普通池以及第5波飞行保底池，早期飞行怪也不能漏贴图。
  const auto normalIds =
      GlobalConfig::getUnlockedMonsterIds(GlobalData::gameLevel);
  std::set<int> monsterIds(normalIds.begin(), normalIds.end());
  const auto flyingIds =
      GlobalConfig::getFifthWaveFlyingIds(GlobalData::gameLevel);
  monsterIds.insert(flyingIds.begin(), flyingIds.end());
  for (const auto &wave : level.waves)
    if (wave.bossCount > 0) {
      const auto bossIds =
          GlobalConfig::getUnlockedMonsterIds(GlobalData::gameLevel, true);
      monsterIds.insert(bossIds.begin(), bossIds.end());
      break;
    }
  for (int monsterId : monsterIds) {
    const MonsterConfig *monConfig = GlobalConfig::getMonsterConfig(monsterId);
    if (!monConfig) {
      LOGE("[TowersRising:GameLoad]::monster config not found (id=%d)",
           monsterId);
      return false;
    }
    _addFrameList(paths, monConfig->frameWalkRes, monConfig->frameWalkNum);
    _addFrameList(paths, monConfig->frameAttackRes, monConfig->frameAttackNum);
    if (!monConfig->skillRes.empty())
      paths.push_back(monConfig->skillRes);
  }

  // 4. 武器与技能图片：武器贴图 + 对应技能资源(is_frame区分单图/序列帧)
  const WeaponConfig *weaponConfig =
      GlobalConfig::getWeaponConfig(GlobalData::playerWeaponId);
  if (weaponConfig) {
    if (!weaponConfig->frameIdleRes.empty()) {
      paths.push_back(weaponConfig->frameIdleRes);
    }
    // 技能资源(武器内嵌skill字段)
    const SkillConfig *skillConfig = &weaponConfig->skill;
    {
      if (skillConfig->isFrame == 0) {
        // 单图
        if (!skillConfig->frameRes.empty()) {
          paths.push_back(skillConfig->frameRes);
        }
      } else {
        // 序列帧目录
        _addFrameList(paths, skillConfig->frameRes + "/",
                      skillConfig->frameNum);
      }
    }
  }
  // 5. 其他资源：音效、经验球贴图、字体
  paths.push_back("audios/player-attack.mp3");
  paths.push_back("audios/hit.mp3");
  const auto *exp =
      GlobalConfig::getBaseRewardConfig(static_cast<int>(EBaseRewardId::Exp));
  paths.push_back(exp ? exp->icon
                      : "images/icons/icons-atlas.atlas#icon-exp.png");
  // 6. 其他资源：字体
  paths.push_back("fonts/ink.fnt");
  paths.push_back("fonts/battle-stats.fnt");
  if (!playerConfig->icon.empty())
    paths.push_back(playerConfig->icon);
  // 本局可能选择到的Buff/技能图标与效果，首次触发前也应命中缓存。
  for (int id : GlobalConfig::getAllBuffIds()) {
    const auto *config = GlobalConfig::getBuffConfig(id);
    if (config && !config->icon.empty())
      paths.push_back(config->icon);
  }
  for (int id : GlobalConfig::getAllSkillIds()) {
    const auto *config = GlobalConfig::getSkillTableConfig(id);
    if (config && !config->icon.empty())
      paths.push_back(config->icon);
  }
  const char *effects[] = {
      "images/effect/ef-buff-3000/ef-buff-3000-atlas.atlas",
      "images/effect/ef-buff-3001/ef-buff-3001-atlas.atlas",
      "images/effect/ef-buff-3006/ef-buff-3006-atlas.atlas",
      "images/effect/ef-buff-3002/ef-buff-3002-atlas.atlas",
      "images/effect/ef-buff-3003/ef-buff-3003-atlas.atlas",
      "images/effect/ef-buff-3004/ef-buff-3004-atlas.atlas",
      "images/effect/ef-buff-3005/ef-buff-3005-atlas.atlas",
      "images/effect/ef-recovery/ef-recovery-atlas.atlas",
      "images/effect/ef-element-upgrade/ef-element-upgrade-atlas.atlas",
  };
  paths.insert(paths.end(), std::begin(effects), std::end(effects));
  const char *common[] = {
      "images/effect/ef-buff-3002/ef-buff-3002-atlas.atlas#image.png",
      "images/effect/ef-hit-drop.png",
      "images/game/game-atlas.atlas",
      "images/game/building-warning.png",
      "images/game/building-seal.png",
      "images/game/building-tower.png",
      "images/game/building-pointer.png",
      "images/game/night-landscape.png",
      "images/game/night-section-rule.png",
      "images/home/home-atlas.atlas",
      "images/game/panel.png",
      "images/border/border-atlas.atlas",
      "images/game/buff-a-card.png",
      "images/game/buff-a-paper-veil.png",
      "audios/bg-game.mp3",
      "audios/hit.mp3",
      "audios/button.mp3",
  };
  paths.insert(paths.end(), std::begin(common), std::end(common));

  // 全量去重(避免同图重复加载)
  std::set<std::string> unique;
  for (const auto &reference : paths)
    unique.insert(SpriteResource::assetPath(reference));
  unique.erase("");
  paths.assign(unique.begin(), unique.end());
  return !paths.empty();
}

void GameLoad::_addFrameList(std::vector<std::string> &paths,
                             const std::string &base, int count) {
  if (base.empty() || count <= 0)
    return;
  if (base.find('#') != std::string::npos) {
    paths.push_back(SpriteResource::assetPath(base));
    return;
  }
  for (int i = 0; i < count; i++) {
    paths.push_back(base + std::to_string(i) + ".png");
  }
}
