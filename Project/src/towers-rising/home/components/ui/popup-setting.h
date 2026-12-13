#ifndef POPUP_SETTING_H
#define POPUP_SETTING_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>

namespace Boo {
    class Node;
    class Node2D;
}

/**
 * @brief 设置弹窗组件(真实美术版)
 * 统一弹窗结构：
 *   根节点(组件挂载,720x1280)
 *     Mask        遮罩(默认图+黑色半透明+UIButton点击关闭+事件拦截)
 *     panel       面板(面板本体,尺寸=底板尺寸573x660,挂事件拦截组件)
 *       bg          底板(popup-panel-0.png,贴合panel,尺寸=panel)
 *       TitleBar    标题栏容器(panel内顶部)
 *         bg          标题线(popup-title-line-0.png)
 *         Title       标题文字"设置"(黑色)
 *       Content     内容区容器(所有内容挂此节点下,子节点坐标=panel局部坐标)
 *         RowBgm      背景音效行(popup-row.png)：标签 + 开关按钮(popup-toggle(开关态图)+开/关)
 *         RowSfx      音效行(popup-row.png)：标签 + 开关按钮(同上)
 *         RowClear    清除缓存行(popup-row.png)：标签 + 清理按钮(popup-btn-clear.png)
 *         Confirm     "确认"按钮(BtnClick.png+UIButton点击关闭)
 *       BtnClose    关闭按钮(popup-btn-close.png,X已内含,panel右上角)
 * 显示时mask直接显示,panel 0.2s内scale 0.5->1；关闭时0.2s内1->0.5后隐藏节点
 */
class PopupSetting : public Boo::Component {
public:
    PopupSetting(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupSetting() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 显示弹窗(节点已隐藏则激活,panel弹出动画)
     */
    void show();

    /**
     * @brief 关闭弹窗(panel 0.2s内1->0.5后隐藏节点)
     */
    void hide();

    // 音频开关状态由GameData管理并持久化。
    static bool isBgmOn();
    static bool isSfxOn();

private:
    void _createMask();
    void _createPanel();
    void _createRow(Boo::Node2D* parent, const std::string& name, float y,
                    const std::string& label);      // 创建设置行(淡青底+标签)
    void _refreshToggle(Boo::Node2D* toggleNode, bool on); // 刷新开关按钮颜色与文字
    void _updatePanelAnim(float deltaTime);

    Boo::Node2D* _m_ndMask;       // 遮罩
    Boo::Node2D* _m_ndPanel;      // 面板(其他元素父节点)
    Boo::Node2D* _m_ndBg;         // 面板背景
    Boo::Node2D* _m_ndContent;    // 内容区容器(所有内容挂此节点下)
    Boo::Node2D* _m_ndTitleBar;   // 标题栏
    Boo::Node2D* _m_ndTitle;      // 标题文字
    Boo::Node2D* _m_ndClose;      // 关闭按钮
    Boo::Node2D* _m_ndRowBgm;     // 背景音效行
    Boo::Node2D* _m_ndRowSfx;     // 音效行
    Boo::Node2D* _m_ndRowClear;   // 清除缓存行
    Boo::Node2D* _m_ndConfirm;    // "确认"按钮

    // panel缩放动画：show 当前->1.0，hide 当前->0.5(结束后隐藏)
    bool _m_isAnimating;          // 动画进行中
    bool _m_clearingCache = false; // 防止切场景前重复清除
    bool _m_isHiding;             // 关闭中(动画结束后隐藏节点)
    float _m_animTime;
    float _m_animDuration;
    float _m_animFromScale;       // 动画起始scale
    float _m_animToScale;         // 动画目标scale

};

REGISTER_COMPONENT(PopupSetting, "PopupSetting")

#endif // POPUP_SETTING_H
