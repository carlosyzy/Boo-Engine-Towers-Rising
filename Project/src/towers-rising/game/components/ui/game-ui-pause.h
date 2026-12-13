#pragma once

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <functional>

class GameUIPause : public Boo::Component {
public:
    GameUIPause(std::string name, Boo::Node* node, std::string uuid = "");

    void OnAwake() override;
    void OnEnable() override {}
    void Update(float) override {}
    void LateUpdate(float) override {}
    void OnDisable() override {}
    void OnDestroy() override {}

    void setOnResume(std::function<void()> callback);

private:
    std::function<void()> _onResume;
    bool _closing = false;
};

REGISTER_COMPONENT(GameUIPause, "game-ui-pause")
