#ifndef GAME_BUFF_SLOW_H
#define GAME_BUFF_SLOW_H
#include <string>
#include "../base/buff-base.h"
#include "core/component/component-register.h"

class GameActor;

// Temporary earth root applied to surviving monsters.
class GameBuffSlow : public BuffBase {
public:
    GameBuffSlow(std::string name, Boo::Node* node, std::string uuid = "");
    ~GameBuffSlow() override;

    void Update(float deltaTime) override;
    void OnDestroy() override;

    /**
     * @brief 初始化(常驻挂载时由GameActor调用)
     * @param target 作用目标(宿主实体)
     */
    void init(GameActor* target);

    void trigger();

private:
    GameActor* _m_target;
    float _m_remaining;
    void _release();

    // 已累计减少的移速值

    Boo::Node2D* _m_effectNode;   // 怪物的特效子节点

    void _playEffect();           // 创建土纹标记
    void _stopEffect();           // 停止播放并销毁效果节点
};

REGISTER_COMPONENT(GameBuffSlow, "GameBuffSlow")

#endif // GAME_BUFF_SLOW_H
