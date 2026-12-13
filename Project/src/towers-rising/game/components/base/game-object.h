#ifndef GAME_OBJECT_H
#define GAME_OBJECT_H
#include <string>
#include "core/component/component.h"

namespace Boo {
    class Node;
}

/**
 * @brief 游戏地图内所有物品的基类
 * 战斗单位(GameActor)、Buff(BuffBase)、技能(SkillBase)均继承自本类。
 * 当前为空骨架，后续按需求扩展公共逻辑。
 */
class GameObject : public Boo::Component {
public:
    GameObject(std::string name, Boo::Node* node, std::string uuid = "");
    ~GameObject() override;
};

#endif // GAME_OBJECT_H
