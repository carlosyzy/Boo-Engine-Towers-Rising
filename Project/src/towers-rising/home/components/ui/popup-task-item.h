#ifndef POPUP_TASK_ITEM_H
#define POPUP_TASK_ITEM_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <functional>
#include <string>
#include <vector>
#include "../../../global/global-config.h"

namespace Boo {
    class Node;
    class Node2D;
}

/**
 * @brief 任务条目数据(任务定义来自代码JSON，当前档次进度由GameData运行时计算)
 */
struct PopupTaskItemData {
    int id = 0;                  // 任务id
    std::string desc;            // 任务描述
    int type = 0;                // 任务类型：0-累积击杀怪物(每日) 1-累积登陆天数(累积)
    std::vector<int> targets;    // 从TaskConfig读取的档次目标，按从低到高显示
    std::vector<RewardItem> reward; // 领取当前档次的奖励(该任务全部档次共用)
    int curProgress = 0;         // 当前进度(刷新显示时由GameData填充)
    int targetProgress = 0;      // 当前档次目标(刷新显示时由GameData填充)
    bool claimed = false;        // 当前档次是否已领取(档次机制下领取后直接进入下一档次，暂不使用)
};

/**
 * @brief 任务弹窗单条任务条目组件
 * 节点结构(item根节点566x70，底图由父弹窗按奇偶设置a/b底图且alpha=0.5，组件挂根节点)：
 *   IdText        条目序号(fs54,纯黑,左对齐@(-267,0)距item左边缘16px,整体高度居中)
 *   DescText      任务描述+进度数字拼接"desc　cur/target"(fs36,#282820,按实测宽度计算中心，左边界不小于-232且距序号16px，右边界距领取按钮16px)
 *   Progress      进度条容器(273x14,@(-95.5,-22)左边缘-232与描述对齐)：Bg底图 + Fill填充(宽度=进度比例)
 *   BtnClaim      领取按钮(98.4x52.5,@(197.5,2))：
 *                 未完成=灰图"未完成"，完成未领取=红图"领取"，已领取=灰图"已领取"
 * 点击"领取"(已完成且未领取)触发回调onClaim(id)，由外部处理奖励发放
 */
class PopupTaskItem : public Boo::Component {
public:
    PopupTaskItem(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupTaskItem() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 设置条目数据与领取回调(刷新序号/描述/进度条/进度数字/按钮状态)
     * @param data 任务数据
     * @param onClaim 领取回调(点击已完成任务的领取按钮时触发，参数为任务id)
     * @param index 条目序号(从1开始递增，显示在进度条左侧)
     */
    void setData(const PopupTaskItemData& data, std::function<void(int)> onClaim, int index = 0);

private:
    void _createNodes();

    PopupTaskItemData _m_data;             // 条目数据
    std::function<void(int)> _m_onClaim;   // 领取回调

    Boo::Node2D* _m_ndDescText;    // 任务描述文字(含拼接的进度数字)
    Boo::Node2D* _m_ndProgress;    // 进度条容器
    Boo::Node2D* _m_ndProgressFill;// 进度条填充
    Boo::Node2D* _m_ndBtnClaim;    // 领取按钮
    Boo::Node2D* _m_ndBtnText;     // 领取按钮文字
};

REGISTER_COMPONENT(PopupTaskItem, "PopupTaskItem")

#endif // POPUP_TASK_ITEM_H
