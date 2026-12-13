#include "game-entity.h"
#include "log.h"
#include "components/game-map.h"
#include "components/game-ui.h"
#include "components/player/game-player.h"
#include "components/monster/game-monster.h"
#include "components/build/game-build.h"
#include "../global/global-config.h"
#include "../global/global-data.h"
#include <algorithm>

EGameState GameEntity::gameState = EGameState::None;
EGameResult GameEntity::gameResult = EGameResult::None;
int GameEntity::gameRound = 0;

int GameEntity::rewardExp = 0;
int GameEntity::rewardPower = 0;
int GameEntity::rewardGold = 0;
std::vector<RewardItem> GameEntity::rewardItems;
BattleReport GameEntity::battleReport;

GameLoad* GameEntity::gameLoad = nullptr;
GameMgr* GameEntity::gameMgr = nullptr;
GameMap* GameEntity::gameMap = nullptr;
GameUI* GameEntity::gameUI = nullptr;
GamePlayer* GameEntity::gamePlayer = nullptr;
GameBuild* GameEntity::gameBuild = nullptr;

std::vector<GameMonster*> GameEntity::gameMonsters;

void GameEntity::addMonster(GameMonster* monster)
{
    if (monster) {
        gameMonsters.push_back(monster);
    }
}

void GameEntity::removeMonster(GameMonster* monster)
{
    auto it = std::find(gameMonsters.begin(), gameMonsters.end(), monster);
    if (it != gameMonsters.end()) {
        gameMonsters.erase(it);
    }
}




void GameEntity::clearResult()
{
    rewardItems.clear();
    battleReport = {};
    gameResult = EGameResult::None;
    rewardExp = 0;
    rewardPower = 0;
    rewardGold = 0;
}

void GameEntity::resetGame()
{
    gameState = EGameState::None;
    gameRound = 0;
    gameMonsters.clear();
}
