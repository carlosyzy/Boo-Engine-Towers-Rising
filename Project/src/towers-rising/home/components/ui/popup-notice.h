#ifndef POPUP_NOTICE_H
#define POPUP_NOTICE_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>

namespace Boo {
    class Node;
    class Node2D;
}

/**
 * @brief 公告弹窗组件(真实美术版)
 * 统一弹窗结构：
 *   根节点(组件挂载,720x1280)
 *     Mask        遮罩(默认图+黑色半透明+UIButton点击关闭+事件拦截)
 *     panel       面板(面板本体,尺寸=底板尺寸570x660,挂事件拦截组件)
 *       bg          底板(popup-panel-0.png,贴合panel,尺寸=panel)
 *       TitleBar    标题栏容器(panel内顶部)
 *         bg          标题线(popup-title-line-0.png)
 *         Title       标题文字(黑色)
 *       Content     内容区容器(所有内容挂此节点下,子节点坐标=panel局部坐标)
 *         Msg         公告信息文本(黑色,支持\n多行)
 *         Acknowledge "我知道了"按钮(BtnClick.png+UIButton点击关闭)
 *       BtnClose    关闭按钮(popup-btn-close.png,X已内含,panel右上角)
 * 显示时mask直接显示,panel 0.2s内scale 0.5->1；关闭时0.2s内1->0.5后隐藏节点
 */
class PopupNotice : public Boo::Component {
public:
    PopupNotice(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupNotice() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 显示弹窗(刷新内容,节点已隐藏则激活,panel弹出动画)
     * @param title 标题文字
     * @param content 公告信息(支持\n换行)
     */
    void show(const std::string& title, const std::string& content);

    /**
     * @brief 关闭弹窗(panel 0.2s内1->0.5后隐藏节点)
     */
    void hide();

private:
    void _createMask();
    void _createPanel();
    void _updatePanelAnim(float deltaTime);

    std::string _m_title;         // 标题
    std::string _m_content;       // 公告信息

    Boo::Node2D* _m_ndMask;       // 遮罩
    Boo::Node2D* _m_ndPanel;      // 面板(其他元素父节点)
    Boo::Node2D* _m_ndBg;         // 面板背景
    Boo::Node2D* _m_ndContent;    // 内容区容器(所有内容挂此节点下)
    Boo::Node2D* _m_ndTitleBar;   // 标题栏
    Boo::Node2D* _m_ndTitle;      // 标题文字
    Boo::Node2D* _m_ndClose;      // 关闭按钮
    Boo::Node2D* _m_ndMsg;        // 公告信息文本
    Boo::Node2D* _m_ndAcknowledge; // "我知道了"按钮

    // panel缩放动画：show 当前->1.0，hide 当前->0.5(结束后隐藏)
    bool _m_isAnimating;          // 动画进行中
    bool _m_isHiding;             // 关闭中(动画结束后隐藏节点)
    float _m_animTime;
    float _m_animDuration;
    float _m_animFromScale;       // 动画起始scale
    float _m_animToScale;         // 动画目标scale
};

REGISTER_COMPONENT(PopupNotice, "PopupNotice")

#endif // POPUP_NOTICE_H
