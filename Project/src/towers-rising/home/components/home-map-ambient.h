#pragma once
#include "core/component/component.h"
#include "core/component/component-register.h"
#include <array>
#include <vector>

namespace Boo { class Node2D; }

// 挂在地图层；花瓣飘落、小鸟横向飞行，公鸡在小范围内缓慢游走。
class HomeMapAmbient : public Boo::Component {
public:
    HomeMapAmbient(std::string name, Boo::Node* node, std::string uuid = "");
    void OnAwake() override;
    void OnEnable() override {}
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override {}
    void OnDisable() override {}
    void OnDestroy() override {}
private:
    struct Petal {
        Boo::Node2D* node = nullptr;
        float x = 0, y = 0, speed = 0, drift = 0, phase = 0, angle = 0;
    };
    struct Bird {
        Boo::Node2D* node = nullptr;
        float x = 0, y = 0, speed = 0, phase = 0, direction = 1;
    };
    void _createPetals(Boo::Node2D* parent);
    void _createBirds(Boo::Node2D* parent);
    void _createRooster(Boo::Node2D* parent);
    void _updateBirds(float deltaTime);
    void _updateRooster(float deltaTime);
    std::vector<Petal> _petals;
    std::array<Bird, 2> _birds;
    Boo::Node2D* _rooster = nullptr;
    static constexpr float kRoosterCenterX = 185.0f;
    static constexpr float kRoosterCenterY = -65.0f;
    float _roosterX = kRoosterCenterX, _roosterY = kRoosterCenterY;
    float _roosterTargetX = kRoosterCenterX, _roosterTargetY = kRoosterCenterY;
    float _roosterWait = 0.0f;
    float _time = 0;
};

REGISTER_COMPONENT(HomeMapAmbient, "HomeMapAmbient")
