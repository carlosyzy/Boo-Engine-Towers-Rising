#ifndef POPUP_TASK_H
#define POPUP_TASK_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>
#include <vector>

#include "popup-task-item.h"

namespace Boo {
    class Node;
    class Node2D;
    class UIListView;
}

/**
 * @brief 任务弹窗组件(代码JSON配置，复用现有条目样式)
 * 统一弹窗结构：
 *   根节点(组件挂载,720x1600)
 *     Mask        遮罩(默认图+黑色半透明+UIButton点击关闭+事件拦截)
 *     panel       面板(面板本体,尺寸=底板尺寸,挂事件拦截组件)
 *       bg          底板(默认图+米黄,贴合panel,尺寸=panel)
 *       TitleBar    标题栏(默认图+深红,中心位于panel上边界,上半部超出panel)
 *         bg          标题栏背景
 *         Title       标题文字"任务"(白色)
 *       Content     任务列表视口(挂UIListView)
 *         content   自动创建的UIMask裁剪容器
 *           TaskItem 任务条目(按需创建与复用)
 *       BtnClose    关闭按钮(默认图+深灰+X,panel右上角)
 * 显示时mask直接显示,panel弹性缩放；关闭时缩小后隐藏节点。
 */
class PopupTask : public Boo::Component {
public:
    PopupTask(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupTask() override;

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
    void setOnRewardsGranted(std::function<void(const std::vector<RewardItem>&)> callback);

    /**
     * @brief 是否存在可领取的任务(主页任务入口红点判断，静态方法供HomeUI在弹窗创建前调用)
     * 任一任务的当前档次已完成且未领取即返回true
     */
    static bool isTaskClaimable();

private:
    void _createMask();
    void _createPanel();
    Boo::Node2D* _createItemNode();
    void _loadTasks();                    // 解析任务配置(id/描述/类型/档次目标/奖励)
    void _refreshTasks();                 // 重建展示任务列表(整条完成的任务不显示)，刷新列表数量
    bool _refreshTaskKill(PopupTaskItemData& data);   // 任务1-累积击杀怪物(每日)：填当前档次进度，整条完成返回false
    bool _refreshTaskLogin(PopupTaskItemData& data);  // 任务2-累积登陆天数(累积)：填当前档次进度，整条完成返回false
    // 各任务当前档次是否可领取(静态：红点判断与领取校验共用同一条件)
    static bool _isKillTaskClaimable(const std::vector<int>& targets);
    static bool _isLoginTaskClaimable(const std::vector<int>& targets);
    void _refreshItems();                 // 刷新所有条目数据(传数据+领取回调)
    void _onTaskClaimed(int taskId);      // 按任务类型分发领取，成功后发奖并刷新列表
    void _updatePanelAnim(float deltaTime);

    Boo::Node2D* _m_ndMask;       // 遮罩
    Boo::Node2D* _m_ndPanel;      // 面板(其他元素父节点)
    Boo::Node2D* _m_ndBg;         // 面板背景
    Boo::Node2D* _m_ndContent;    // 内容区容器(所有内容挂此节点下)
    Boo::Node2D* _m_ndTitleBar;   // 标题栏
    Boo::Node2D* _m_ndTitle;      // 标题文字
    Boo::Node2D* _m_ndClose;      // 关闭按钮
    Boo::UIListView* _m_listView = nullptr;

    std::vector<PopupTaskItem*> _m_items;       // 任务条目组件(创建一次复用)
    std::vector<PopupTaskItemData> _m_tasks;    // 任务配置(JSON解析一次)
    std::vector<PopupTaskItemData> _m_viewTasks;// 展示任务列表(show/领取后重建，整条完成的任务不包含)
    std::function<void(const std::vector<RewardItem>&)> _m_onRewardsGranted;

    // panel缩放动画：show 当前->1.0，hide 当前->0.5(结束后隐藏)
    bool _m_isAnimating;          // 动画进行中
    bool _m_isHiding;             // 关闭中(动画结束后隐藏节点)
    float _m_animTime;
    float _m_animDuration;
    float _m_animFromScale;       // 动画起始scale
    float _m_animToScale;         // 动画目标scale
};

REGISTER_COMPONENT(PopupTask, "PopupTask")

#endif // POPUP_TASK_H
