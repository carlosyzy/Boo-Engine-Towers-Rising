#pragma once
#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>
class GameMonsterSkill : public Boo::Component {
public:
    GameMonsterSkill(std::string name, Boo::Node* node, std::string uuid = "");
    void OnAwake() override;
    void OnEnable() override {}
    void OnDisable() override {}
    void OnDestroy() override {}
    void LateUpdate(float) override {}
    void Update(float deltaTime) override;
    void init(float dx, float dy, int damage, float distance, bool player, int monsterId = 2003);
private:
    float _dx=1, _dy=0, _distance=500, _travel=0;
    int _damage=0;
    float _rotation=0.0f;
    bool _spin=false;
    bool _player=true, _ready=false;
};
REGISTER_COMPONENT(GameMonsterSkill, "GameMonsterSkill")
