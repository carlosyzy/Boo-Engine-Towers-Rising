#ifndef GAME_UI_SUCCESS_H
#define GAME_UI_SUCCESS_H

#include "core/component/component.h"
#include "core/component/component-register.h"

class GameUISuccess : public Boo::Component {
public:
    GameUISuccess(std::string name, Boo::Node* node, std::string uuid = "");
    void OnAwake() override;
    void OnEnable() override {}
    void Update(float) override {}
    void LateUpdate(float) override {}
    void OnDisable() override {}
    void OnDestroy() override {}

protected:
    GameUISuccess(std::string name, Boo::Node* node, std::string uuid, bool win);

private:
    void _close();

    const bool _win;
    bool _closing = false;
};

REGISTER_COMPONENT(GameUISuccess, "GameUISuccess")

#endif
