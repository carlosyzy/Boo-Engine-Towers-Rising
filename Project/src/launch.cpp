#include "launch.h"
#include "boo.h"
#include "log.h"
#include "towers-rising/towers-rising.h"

Launch::Launch()
{
    this->_init();
}
Launch::~Launch() {}

void Launch::_init()
{
    Boo::event->on(Boo::EventEngine_Launch, [this]()
                   { this->onLaunch(); });
}

void Launch::onLaunch()
{
    LOGI("[TowersRising:Launch]::onLaunch");
    TowersRising *game = new TowersRising();
    game->init();
}