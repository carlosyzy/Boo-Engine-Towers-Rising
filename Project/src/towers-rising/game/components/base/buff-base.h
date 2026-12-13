#ifndef BUFF_BASE_H
#define BUFF_BASE_H
#include <string>
#include "core/component/component.h"
#include "game-object.h"

namespace Boo {
    class Node;
    class Node2D;
}

// Buff id(kBuffIdXxx)统一定义在global-config.h

/**
 * @brief Buff系统专用基类(继承自GameObject)
 * Buff组件(灼烧/迟钝/雷电等)的公共基类。
 * Buff组件挂在目标实体节点下的子节点(ndBuff)上，效果结束后销毁该子节点；
 * 常驻Buff(如净化)直接挂在实体根节点上。
 */
class BuffBase : public GameObject {
public:
    BuffBase(std::string name, Boo::Node* node, std::string uuid = "");
    ~BuffBase() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

protected:
    Boo::Node2D* _m_node;    // Buff节点
};

#endif // BUFF_BASE_H
