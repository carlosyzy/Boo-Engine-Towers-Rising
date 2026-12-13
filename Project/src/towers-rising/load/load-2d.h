#pragma once
#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>
#include <vector>

class LoadUI;

class Load2D : public Boo::Component {
public:
    Load2D(std::string name, Boo::Node* node, std::string uuid = "");
    void OnAwake() override;
    void OnEnable() override {}
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override {}
    void OnDisable() override {}
    void OnDestroy() override;
private:
    void _startLoading();
    void _collectResourcePaths();
    void _loadNextBatch();
    void _retry();

    enum class State { Waiting, Loading, Failed, Complete, Leaving };
    State _state = State::Waiting;
    LoadUI* _ui = nullptr;
    std::vector<std::string> _paths;
    size_t _loaded = 0;
    int _taskId = -1;
    float _elapsed = 0;
    bool _firstFrame = true;
    bool _batchPending = false;
};

REGISTER_COMPONENT(Load2D, "Load2D")
