#ifndef POPUP_ELEMENT_MSG_H
#define POPUP_ELEMENT_MSG_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>

namespace Boo {
    class Node;
    class Node2D;
}

// 建筑详情：居中标题、建筑预览及右上角等级、升级条件卡片。
class PopupElementMsg : public Boo::Component {
public:
    PopupElementMsg(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupElementMsg() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    // 设置当前显示的元素名字（后续icon/标题/等级使用）
    void setElementName(const std::string& name);
    std::string getElementName() const { return _m_elementName; }

    /**
     * @brief 显示弹窗(刷新内容,节点已隐藏则激活,panel弹出动画)
     * @param title 标题
     * @param level 当前等级
     * @param elementImage 元素图片名称(如"Farm"，显示 images/element/Farm{level}.png)
     * @param desc 描述信息
     */
    void show(const std::string& title, int level, const std::string& elementImage, const std::string& desc);

    /**
     * @brief 关闭弹窗(panel 0.2s内1->0.5后隐藏节点)
     */
    void hide();

private:
    void _createMask();
    void _createPanel();
    void _layoutIcon();
    void _refreshRequirements(int level);
    void _updatePanelAnim(float deltaTime);

    std::string _m_elementName;   // 当前元素名字
    std::string _m_iconResource;
    std::string _m_desc;          // 描述信息

    Boo::Node2D* _m_ndMask;       // 遮罩
    Boo::Node2D* _m_ndPanel;      // 面板(其他元素父节点)
    Boo::Node2D* _m_ndBg;         // 面板背景
    Boo::Node2D* _m_ndContent;    // 内容区容器(所有内容挂此节点下)
    Boo::Node2D* _m_ndTitleBar;   // 标题栏
    Boo::Node2D* _m_ndTitle;      // 标题
    Boo::Node2D* _m_ndExit;       // 退出按钮 BtnExit
    Boo::Node2D* _m_ndLevel;      // 等级
    Boo::Node2D* _m_ndIcon;       // 元素图片
    Boo::Node2D* _m_ndMsg;        // 描述文本

    // panel缩放动画：show 当前->1.0，hide 当前->0.5(结束后隐藏)
    bool _m_isAnimating;          // 动画进行中
    bool _m_isHiding;             // 关闭中(动画结束后隐藏节点)
    float _m_animTime;
    float _m_animDuration;
    float _m_animFromScale;       // 动画起始scale
    float _m_animToScale;         // 动画目标scale
};

REGISTER_COMPONENT(PopupElementMsg, "PopupElementMsg")

#endif // POPUP_ELEMENT_MSG_H
