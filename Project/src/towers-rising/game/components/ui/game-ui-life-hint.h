#ifndef GAME_UI_LIFE_HINT_H
#define GAME_UI_LIFE_HINT_H
#include "core/component/component-register.h"
#include <string>
#include "../base/game-object-type.h"

namespace Boo {
    class Node;
    class Node2D;
    class UIBMFontText;
}

/**
 * @brief 生命变化数字组件(挂在top节点下的临时数字节点上)
 * OnAwake创建UIBMFontText文本，init设置数值文本与颜色(按实体类型)。
 * 怪物掉血显示深黑色数字，暴击附带文字；其他目标与回血沿用数字提示。
 * 每帧向上飘动并渐隐，达到持续时长后销毁自身节点。
 * 由GameMap::spawnLifeHint创建并init，播放完毕自动销毁。
 */
class GameUILifeHint : public Boo::Component {
public:
    GameUILifeHint(std::string name, Boo::Node* node, std::string uuid = "");
    ~GameUILifeHint() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 初始化生命变化数字：设置数值文本与颜色(按实体类型区分)
     * @param value 数值(增加显示 "+{value}"，减少显示 "-{value}"，暴击前缀"暴击")
     * @param type 被作用目标类型(决定颜色：玩家/建筑黑色，怪物黑红)
     * @param add true=增加生命(+号)，false=减少生命(-号)
     * @param crit true=暴击掉血；在伤害数值前显示“暴击”
     */
    void init(int value, EObjectType type, bool add = false, bool crit = false, bool dodge = false);

private:
    Boo::Node2D* _m_node;          // 数字根节点(top子节点)
    Boo::UIBMFontText* _m_text;    // 文本组件

    float _m_lifeTimer;            // 存活计时(秒)
    float _m_totalLife;            // 总存活时长(秒)
    float _m_floatSpeed;           // 向上飘动速度(像素/秒)
    float _m_colorR;               // 文本颜色R
    float _m_colorG;               // 文本颜色G
    float _m_colorB;               // 文本颜色B
};

REGISTER_COMPONENT(GameUILifeHint, "GameUILifeHint")

#endif // GAME_UI_LIFE_HINT_H
