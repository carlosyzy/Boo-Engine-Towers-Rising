#ifndef GAME_UI_FAIL_H
#define GAME_UI_FAIL_H

#include "game-ui-success.h"

class GameUIFail final : public GameUISuccess {
public:
    GameUIFail(std::string name, Boo::Node* node, std::string uuid = "")
        : GameUISuccess(name, node, uuid, false) {}
};

REGISTER_COMPONENT(GameUIFail, "GameUIFail")

#endif
