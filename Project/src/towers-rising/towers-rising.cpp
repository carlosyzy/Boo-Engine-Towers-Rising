#include "towers-rising.h"
#include "home/home-scene.h"
#include "load/load-scene.h"
#include "game/game-scene.h"
#include "global/global-data.h"
#include "boo.h"
#include "log.h"

TowersRising* TowersRising::s_instance = nullptr;

TowersRising::TowersRising()
{
	s_instance = this;
}

TowersRising::~TowersRising()
{
	if (s_instance == this) {
		s_instance = nullptr;
	}
}

TowersRising* TowersRising::getInstance()
{
	return s_instance;
}

void TowersRising::init()
{
	LOGI("[TowersRising:TowersRising]::init");
	openLoadScene();
}

void TowersRising::openLoadScene()
{
	LoadScene loadScene;
	loadScene.create();
}

void TowersRising::destroy()
{
	LOGI("[TowersRising:TowersRising]::destroy");
}

void TowersRising::openHomeScene()
{
	LOGI("[TowersRising:TowersRising]::openHomeScene");
	HomeScene *homeScene = new HomeScene();
	homeScene->create();
}

void TowersRising::openGameScene()
{
	LOGI("[TowersRising:TowersRising]::openGameScene");
	GameScene *gameScene = new GameScene();
	gameScene->create();
}
