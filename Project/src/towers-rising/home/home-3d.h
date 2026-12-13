#ifndef HOME_3D_H
#define HOME_3D_H

#include "core/component/component.h"
#include "core/component/component-register.h"

namespace Boo {
    class Node;
    class Node3D;
}

class Home3D : public Boo::Component {
public:
    Home3D(std::string name, Boo::Node* node, std::string uuid = "");
    ~Home3D() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

private:
    void createCamera3D();
};

REGISTER_COMPONENT(Home3D, "Home3D")

#endif // HOME_3D_H
