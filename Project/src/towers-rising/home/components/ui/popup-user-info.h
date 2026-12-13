#ifndef POPUP_USER_INFO_H
#define POPUP_USER_INFO_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <functional>
#include <string>
#include <vector>

namespace Boo {
    class Node;
    class Node2D;
}

/**
 * @brief 玩家个人信息弹窗组件(占位图版本，纯色块区分层级)
 * 统一弹窗结构：
 *   根节点(组件挂载,720x1600)
 *     Mask        遮罩(默认图+黑色半透明+UIButton点击关闭+事件拦截)
 *     panel       面板(面板本体,尺寸=底板尺寸,挂事件拦截组件)
 *       bg          底板(默认图+米黄,贴合panel,尺寸=panel)
 *         InfoArea    个人信息区(默认图+淡青)
 *           avatar      头像(与主页一致：Player表icon)
 *           border      头像框(与主页一致：当前称号对应图集帧)
 *           LevelLabel/LevelValue   玩家等级
 *           GoldLabel/GoldValue     玩家金币
 *         RoleArea    玩家显示面板(默认图+淡蓝,正方形500x500)
 *           RoleAnim    当前角色序列帧动画(待机帧循环播放,高400宽按图片宽高比计算,不缩放)
 *         PowerArea   战力区(默认图+淡黄,叠加在RoleArea底部,下边界与RoleArea下边界对齐)
 *           PowerLabel/PowerValue   当前战力
 *       TitleBar    标题栏(默认图+深红,中心位于panel上边界,上半部超出panel)
 *         bg          标题栏背景
 *         Title       标题文字"个人信息"(白色)
 *       BtnClose    关闭按钮(默认图+深灰+X,panel右上角)
 * 显示时mask直接显示,panel 0.2s内scale 0.5->1；关闭时0.2s内1->0.5后隐藏节点
 */
class PopupUserInfo : public Boo::Component {
public:
    PopupUserInfo(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupUserInfo() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 显示弹窗(刷新等级/金币/战力/头像/角色动画,节点已隐藏则激活,panel弹出动画)
     */
    void show();

    /**
     * @brief 关闭弹窗(panel 0.2s内1->0.5后隐藏节点)
     */
    void hide();

    /**
     * @brief 设置头像点击回调(点击InfoArea头像时触发，由外部打开称号弹窗)
     */
    void setOnTitleClick(std::function<void()> callback) { _m_onTitleClick = callback; }

    /**
     * @brief 按当前装备称号刷新头像边框贴图(称号弹窗装备后由外部调用)
     */
    void refreshTitleBorder();
    void refreshStats(); // 刷新属性文本，不重新显示弹窗或播放动画

private:
    void _createMask();
    void _createPanel();
    void _buildFrameList(const std::string& base, int count, std::vector<std::string>& out); // 构建序列帧路径
    void _updatePanelAnim(float deltaTime);

    Boo::Node2D* _m_ndMask;       // 遮罩
    Boo::Node2D* _m_ndPanel;      // 面板(其他元素父节点)
    Boo::Node2D* _m_ndBg;         // 面板背景
    Boo::Node2D* _m_ndContent;    // 内容区容器(所有内容挂此节点下)
    Boo::Node2D* _m_ndTitleBar;   // 标题栏
    Boo::Node2D* _m_ndTitle;      // 标题文字
    Boo::Node2D* _m_ndClose;      // 关闭按钮
    Boo::Node2D* _m_ndInfoArea;   // 个人信息区
    Boo::Node2D* _m_ndRoleArea;   // 角色展示区
    Boo::Node2D* _m_ndPowerArea;  // 属性行1(战力值/生命值)
    Boo::Node2D* _m_ndAttrArea;   // 属性行2(移速/射速)

    std::function<void()> _m_onTitleClick;  // 头像点击回调(外部打开称号弹窗)

    // panel缩放动画：show 当前->1.0，hide 当前->0.5(结束后隐藏)
    bool _m_isAnimating;          // 动画进行中
    bool _m_isHiding;             // 关闭中(动画结束后隐藏节点)
    float _m_animTime;
    float _m_animDuration;
    float _m_animFromScale;       // 动画起始scale
    float _m_animToScale;         // 动画目标scale
};

REGISTER_COMPONENT(PopupUserInfo, "PopupUserInfo")

#endif // POPUP_USER_INFO_H
