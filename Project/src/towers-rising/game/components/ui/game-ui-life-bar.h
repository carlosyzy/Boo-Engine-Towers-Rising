#ifndef GAME_UI_LIFE_BAR_H
#define GAME_UI_LIFE_BAR_H
#include "core/component/component-register.h"
#include <string>

namespace Boo {
    class Node;
    class Node2D;
    class UISprite;
}

/**
 * @brief 生命条组件(挂载在top节点下的生命条节点上)
 * 三层结构：
 * - Panel(底框)：life-panel.png
 * - White(白条)：life-bar.png，白色，受击时渐变收缩到目标进度
 * - Color(色条)：life-bar.png，绿色(玩家/建筑物)或红色(怪物)，受击时立即变化到最终进度
 * 默认隐藏(节点setActive(false))，首次受击(setHp)时激活显示，之后一直显示。
 * init传入跟随节点(玩家/怪物/建筑物节点)，每帧LateUpdate跟随其位置(头顶偏上)。
 */
class GameUILifeBar : public Boo::Component {
public:
    GameUILifeBar(std::string name, Boo::Node* node, std::string uuid = "");
    ~GameUILifeBar() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 初始化生命条：设置跟随节点与色条颜色
     * @param followNode 跟随的实体节点(玩家/怪物/建筑物)，生命条显示在其头顶
     * @param green true绿色(玩家/建筑物)，false红色(怪物)
     */
    void init(Boo::Node2D* followNode, bool green);

    /**
     * @brief 调整生命条尺寸(默认221x18，玩家/怪物可调为70x12)
     * 底框与内条按比例缩放
     */
    void setBarSize(float w, float h);

    /**
     * @brief 设置固定Y偏移(相对实体坐标，如建筑物+150)
     * 设置后不再使用"头顶偏上"的自动偏移
     */
    void setCustomOffsetY(float y);

    /**
     * @brief 设置生命条显隐(玩家死亡期间隐藏，复活后恢复显示)
     * 与首次受击激活逻辑独立，不重置白条渐变状态
     */
    void setBarVisible(bool visible);

    /**
     * @brief 更新血量显示(受击时由GameActor调用)
     * 首次调用激活显示；色条立即变化到目标进度，白条渐变收缩到目标进度
     * @param hp 当前血量
     * @param maxHp 最大血量
     */
    void setHp(int hp, int maxHp);

private:
    void _updateBars();      // 按进度刷新白条/色条宽度
    void _updatePosition();  // 按跟随节点位置刷新生命条位置

    Boo::Node2D* _m_node;        // 生命条根节点(top子节点)
    Boo::Node2D* _m_followNode;  // 跟随的实体节点
    Boo::Node2D* _m_panelNode;   // 底框节点(第一层)
    Boo::Node2D* _m_whiteNode;   // 白条节点(第二层)
    Boo::Node2D* _m_colorNode;   // 色条节点(第三层，玩家/建筑绿色，怪物红色)
    float _m_innerW;             // 内条宽度(随生命条尺寸缩放)
    float _m_innerH;             // 内条高度
    float _m_innerOffsetX;       // 内条距底框左边距
    bool _m_autoOffset;          // 是否使用头顶自动偏移(否则使用_m_offsetY)
    float _m_offsetY;            // 固定Y偏移(相对实体坐标)
    float _m_whiteRatio;         // 白条当前进度(渐变收缩)
    float _m_targetRatio;        // 目标进度(血量比例，色条立即到达)
    bool _m_shown;               // 是否已激活显示(首次受击后一直显示)
};

REGISTER_COMPONENT(GameUILifeBar, "GameUILifeBar")

#endif // GAME_UI_LIFE_BAR_H
