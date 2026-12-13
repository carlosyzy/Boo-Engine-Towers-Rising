#ifndef UI_POPUP_REWARD_H
#define UI_POPUP_REWARD_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>
#include <deque>
#include <functional>
#include <vector>
#include "../../global/global-config.h"

namespace Boo {
    class Node;
    class Node2D;
}

/**
 * @brief 通用奖励弹窗，沿用设计稿“挑战成功”的卷轴样式
 *   根节点
 *     Mask        黑色半透明遮罩，点击面板外区域关闭
 *     panel       600x480卷轴，中心偏上100；每页最多两行、每行四个；仅拦截输入，点击不关闭
 *       bg          单个UISprite直接显示reward-scroll.png，尺寸由代码设置
 *       Title       暗红色“获得奖励”
 *       Content     RewardsList/RewardItem：80x80 Icon、30号单行Text（如“体力x3”）
 *                   单行水平、垂直居中；多行固定四列，末行空位保留
 *     CloseHint   面板下方显示“点击空白区域关闭”
 * 显示时panel以0.4s弹性放大；关闭时以0.15s缩小并通知所属UI。
 */
class UIPopupReward : public Boo::Component {
public:
    UIPopupReward(std::string name, Boo::Node* node, std::string uuid = "");
    ~UIPopupReward() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 初始化关闭监听；创建弹窗时由所属UI调用一次，复用时保留。
     */
    void init(std::function<void()> onClose);

    // 只展示当前这一批奖励；排队由HomeUI/GameUI的showReward处理。
    void show(const std::vector<RewardItem>& rewards, float autoCloseSeconds = 0.0f, int titleId = 0);

    /**
     * @brief 关闭弹窗(panel 0.15s内1->0.5后隐藏节点)
     */
    void hide();
    bool isShowing() const { return _m_isShowing; }

private:
    void _createMask();
    void _createPanel();
    void _layoutPanel(int rows);
    void _updatePanelAnim(float deltaTime);
    void _refreshCloseHintText();
    void _showReward();
    void _refreshRewardItems();
    Boo::Node2D* _createRewardItem(int index);
    void _bindRewardItem(Boo::Node2D* item, int index);

    std::vector<RewardItem> _m_displayRewards;
    std::deque<std::vector<RewardItem>> _m_rewardPages; // 超过八项时按页展示，单页始终不超过两行
    std::function<void()> _m_onClose;
    bool _m_isShowing = false;
    bool _m_needsShow = false; // 尚未Awake时先记录当前批次，OnEnable后展示

    float _m_autoCloseSeconds = 0.0f;
    float _m_autoCloseRemaining = 0.0f;
    int _m_titleRewardId = 0;
    std::string _m_title;         // 标题

    Boo::Node2D* _m_ndMask;       // 遮罩
    Boo::Node2D* _m_ndPanel;      // 面板(其他元素父节点)
    Boo::Node2D* _m_ndBg;         // 面板背景
    Boo::Node2D* _m_ndContent;    // 内容区容器(奖励内容挂此节点下)
    Boo::Node2D* _m_ndTitle;      // 标题文字
    Boo::Node2D* _m_ndCloseHint = nullptr;

    // panel缩放动画：show 当前->1.0，hide 当前->0.5(结束后隐藏)
    bool _m_isAnimating;          // 动画进行中
    bool _m_isHiding;             // 关闭中(动画结束后隐藏节点)
    float _m_animTime;
    float _m_animDuration;
    float _m_animFromScale;       // 动画起始scale
    float _m_animToScale;         // 动画目标scale
};

REGISTER_COMPONENT(UIPopupReward, "UIPopupReward")

#endif // UI_POPUP_REWARD_H
