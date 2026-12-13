#pragma once
#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>
#include <vector>

class LoadUI;

// 独立的局内资源加载层：先显示背景，0.1秒后收集并分批加载本局资源。
class GameLoad : public Boo::Component {
public:
    GameLoad(std::string name, Boo::Node* node, std::string uuid = "");
    void OnAwake() override;
    void OnEnable() override {}
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override {}
    void OnDisable() override {}
    void OnDestroy() override;
private:
    enum class State { Waiting, Loading, Ready, Entering, Finished, Failed };
    void _startLoading();
    bool _collectResourcePaths(std::vector<std::string>& paths);
    void _addFrameList(std::vector<std::string>& paths, const std::string& base, int count);
    void _loadNextBatch();
    void _initializeScene();
    void _fail();
    void _retry();

    State _state = State::Waiting;
    LoadUI* _ui = nullptr;
    std::vector<std::string> _paths;
    size_t _loaded = 0;
    int _taskId = -1;
    float _elapsed = 0;
    bool _firstFrame = true;
    bool _batchPending = false;
};
REGISTER_COMPONENT(GameLoad, "GameLoad")
