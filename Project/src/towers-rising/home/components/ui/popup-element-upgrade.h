#ifndef POPUP_ELEMENT_UPGRADE_H
#define POPUP_ELEMENT_UPGRADE_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>

namespace Boo {
    class Node;
    class Node2D;
}

// C方案升级弹窗：664x896卷轴，双列建筑/产出对照、动态奖励、消耗与升级按钮。
class PopupElementUpgrade : public Boo::Component {
public:
    PopupElementUpgrade(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupElementUpgrade() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 显示弹窗(刷新内容,节点已隐藏则激活,panel弹出动画)
     * @param title 标题
     * @param elementName 元素名称(如"Farm"/"Home"，用于GameData读写)
     * @param level 当前等级
     * @param cost 升级消耗金币
     */
    void show(const std::string& title, const std::string& elementName, int level, int cost);

    /**
     * @brief 关闭弹窗(panel 0.2s内1->0.5后隐藏节点)
     */
    void hide();

private:
    void _createMask();
    void _createPanel();
    void _layoutBuildings();
    void _updatePanelAnim(float deltaTime);

    std::string _m_elementName;          // 元素名称(用于GameData读写)
    std::string _m_curResource, _m_nextResource;
    int _m_cost;                         // 升级消耗金币

    Boo::Node2D* _m_ndMask;              // 遮罩
    Boo::Node2D* _m_ndPanel;             // 面板(其他元素父节点)
    Boo::Node2D* _m_ndBg;                // 背景 PopupPanel1
    Boo::Node2D* _m_ndContent;           // 内容区容器(所有内容挂此节点下)
    Boo::Node2D* _m_ndTitleBar;          // 标题栏
    Boo::Node2D* _m_ndTitle;             // 标题
    Boo::Node2D* _m_ndBtnUpgrade;        // 升级按钮
    Boo::Node2D* _m_ndUpgrade;           // 升级图标
    Boo::Node2D* _m_ndUpgradeText;       // 升级消耗金币
    Boo::Node2D* _m_ndCoin;              // 费用行金币图标
    Boo::Node2D* _m_ndCur;               // 当前等级元素图
    Boo::Node2D* _m_ndNext;              // 下一等级元素图
    Boo::Node2D* _m_ndCurLevel;          // 当前等级文本
    Boo::Node2D* _m_ndNextLevel;         // 下一等级文本
    Boo::Node2D* _m_ndBtnClose;          // 关闭按钮

    // panel缩放动画：show 当前->1.0，hide 当前->0.5(结束后隐藏)
    bool _m_isAnimating;
    bool _m_isHiding;
    float _m_animTime;
    float _m_animDuration;
    float _m_animFromScale;              // 动画起始scale
    float _m_animToScale;                // 动画目标scale
};

REGISTER_COMPONENT(PopupElementUpgrade, "PopupElementUpgrade")

#endif // POPUP_ELEMENT_UPGRADE_H
