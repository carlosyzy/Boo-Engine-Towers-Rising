#ifndef POPUP_SIGNIN_H
#define POPUP_SIGNIN_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <functional>
#include <string>
#include <vector>

#include "popup-signin-item.h"
#include "../../../global/global-config.h"

namespace Boo {
    class Node;
    class Node2D;
}

/**
 * @brief 签到弹窗组件(占位图版本，7日签到)
 * 统一弹窗结构：
 *   根节点(组件挂载,720x1280)
 *     Mask        遮罩(默认图+黑色半透明+UIButton点击关闭+事件拦截)
 *     panel       面板(面板本体,652x793@(0,-10.5),挂事件拦截组件)
 *       bg          底板(popup-panel-0.png,贴合panel,尺寸=panel)
 *       TitleBar    标题栏(@(0,0),子节点直接用panel局部坐标)
 *         bg          标题细线(popup-title-line-0.png 532x2@(0,268.5))
 *         Title       标题文字"签到"(fs83,#282820@(0,299))
 *       Content     签到内容区(@(0,0),尺寸=panel,所有内容挂此节点下)
 *         SignInItem x6  普通格(152x180,2行3列:列x=-186/-11/163,行y=124.5/-74,行底图r1/r2)
 *         SignInItem x1  第7日特殊格(530x139@(3,-257),底图popup-signin-item7.png)
 *       BtnClose    关闭按钮(popup-btn-close.png 38x36@(285,331.5),X已内含图中,原Text隐藏)
 * 签到奖励配置为本文件cpp内的JSON字面量(kSignInRewards，key=天数，值为奖励数组可多项)
 * 显示时mask直接显示,panel 0.15s内scale 0.5->1；关闭时0.15s内1->0.5后隐藏节点
 */
class PopupSignIn : public Boo::Component {
public:
    PopupSignIn(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupSignIn() override;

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
     * @brief 关闭弹窗(panel 0.15s内1->0.5后隐藏节点)
     */
    void hide();

    /**
     * @brief 设置领取回调，由HomeUI统一入账并展示当日奖励
     */
    void setOnRewardsGranted(std::function<void(const std::vector<RewardItem>&)> callback);

private:
    void _createMask();
    void _createPanel();
    Boo::Node2D* _createItemNode(float x, float y, const std::string& texture);        // 创建普通签到格(152x180)并挂组件,创建后父级覆盖底图纹理
    Boo::Node2D* _createSpecialItemNode(float x, float y, const std::string& texture); // 创建第7日特殊格(530x139)并挂组件,创建后父级覆盖底图纹理
    void _refreshSigninStates();                         // 按GameData签到进度刷新各天状态/今日焦点(绿底)并下发签到格
    void _refreshItems();                                // 刷新所有签到格(传数据+签到回调)
    void _onSignInClaimed(int day);                      // 签到领取：更新进度/时间写缓存，发奖励后刷新
    void _updatePanelAnim(float deltaTime);

    Boo::Node2D* _m_ndMask;       // 遮罩
    Boo::Node2D* _m_ndPanel;      // 面板(其他元素父节点)
    Boo::Node2D* _m_ndBg;         // 面板背景
    Boo::Node2D* _m_ndContent;    // 内容区容器(所有内容挂此节点下)
    Boo::Node2D* _m_ndTitleBar;   // 标题栏
    Boo::Node2D* _m_ndTitle;      // 标题文字
    Boo::Node2D* _m_ndClose;      // 关闭按钮

    std::vector<PopupSignInItem*> _m_items;       // 签到格组件(创建一次复用)
    std::vector<PopupSignInItemData> _m_signins;  // 签到数据(kSignInRewards JSON配置1~7天)
    std::function<void(const std::vector<RewardItem>&)> _m_onRewardsGranted;

    // panel缩放动画：show 当前->1.0，hide 当前->0.5(结束后隐藏)
    bool _m_isAnimating;          // 动画进行中
    bool _m_isHiding;             // 关闭中(动画结束后隐藏节点)
    float _m_animTime;
    float _m_animDuration;
    float _m_animFromScale;       // 动画起始scale
    float _m_animToScale;         // 动画目标scale
};

REGISTER_COMPONENT(PopupSignIn, "PopupSignIn")

#endif // POPUP_SIGNIN_H
