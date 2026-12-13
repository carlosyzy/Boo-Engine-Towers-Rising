#ifndef SKILL_BASE_H
#define SKILL_BASE_H
#include <string>
#include "core/component/component.h"
#include "game-object.h"

namespace Boo {
    class Node;
    class Node2D;
}

/**
 * @brief 技能系统专用基类(继承自GameObject)
 * 预留给后续技能系统使用的公共基类，当前为空骨架。
 */
class SkillBase : public GameObject {
public:
    SkillBase(std::string name, Boo::Node* node, std::string uuid = "");
    ~SkillBase() override;

    void OnAwake() override;

protected:
    Boo::Node2D* _m_node;    // 技能节点
};

#endif // SKILL_BASE_H
