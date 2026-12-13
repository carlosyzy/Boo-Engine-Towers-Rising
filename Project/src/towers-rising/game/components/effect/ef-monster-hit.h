#ifndef EF_MONSTER_HIT_H
#define EF_MONSTER_HIT_H
#include "core/component/component-register.h"
#include <string>

namespace Boo {
    class Node;
    class Node2D;
    class UIParticle;
}

/**
 * @brief 怪物受击特效组件(挂在top节点下的特效节点上)
 * OnAwake创建粒子子节点并绑定UIParticle组件(粒子参数后续手动设置)。
 * play()：播放粒子，有效状态置true并开始计时；
 * 计时超过 粒子持续时间duration + 生命周期lifeTime 之和时播放完毕，
 * 有效状态置false(节点常驻，等待GameMap对象池下次复用)。
 */
class EfMonsterHit : public Boo::Component {
public:
    EfMonsterHit(std::string name, Boo::Node* node, std::string uuid = "");
    ~EfMonsterHit() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 播放受击特效：播放粒子，有效状态置true并开始计时
     * 总时长在此时从粒子组件读取(持续时间+生命周期，参数可随时手动调整)
     * @param buffId 攻击者携带的属性 ID，用于非怪物目标的粒子配色。
     * @param monsterHit 目标为怪物时使用固定红色。
     */
    void play(int buffId = 0, bool monsterHit = false);

    /**
     * @brief 有效状态(播放中)；false表示已播放完毕，可被对象池复用
     */
    bool isPlaying() const { return _m_playing; }

private:
    Boo::Node2D* _m_node;         // 特效根节点(top子节点，非渲染)
    Boo::Node2D* _m_particleNode; // 粒子子节点
    Boo::UIParticle* _m_particle; // 粒子组件(参数后续手动设置)

    bool _m_playing;       // 有效状态(播放中)
    float _m_playTimer;    // 播放计时(秒)
    float _m_totalDuration; // 播放总时长(duration+lifeTime，play时读取)
};

REGISTER_COMPONENT(EfMonsterHit, "EfMonsterHit")

#endif // EF_MONSTER_HIT_H
