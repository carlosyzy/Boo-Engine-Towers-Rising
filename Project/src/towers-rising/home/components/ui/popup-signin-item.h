#ifndef POPUP_SIGNIN_ITEM_H
#define POPUP_SIGNIN_ITEM_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <functional>
#include <string>
#include <vector>

namespace Boo {
    class Node;
    class Node2D;
    class UISprite;
}

/**
 * @brief 签到条目状态
 */
enum class ESignInState {
    Locked = 0,     // 未到签到日
    Claimable = 1,  // 今日可签
    Claimed = 2,    // 已签到
};

/**
 * @brief 签到奖励项(kSignInRewards数组项)
 */
struct PopupSignInRewardData {
    int itemId = 0;   // 基础奖励id：1=金币 2=体力 3=经验，图标读取全局奖励映射
    int count = 0;    // 数量
};

/**
 * @brief 签到条目数据(弹窗内传递，占位阶段由代码构造)
 */
struct PopupSignInItemData {
    int id = 0;                                    // 签到日(1~7)
    std::vector<PopupSignInRewardData> rewards;    // 当天奖励(可配多项)
    ESignInState state = ESignInState::Locked;     // 签到状态
    bool highlight = false;                        // 今日焦点(绿底)：跨天可领=signinDay天，今天已领=signinDay-1天(最近领取的天)
};

/**
 * @brief 签到弹窗单日条目组件
 * 节点结构(组件挂item根节点，尺寸由父弹窗创建：普通格152x180/第7日特殊格502x139)：
 *   IdText      签到日(普通格"第N天"fs40@(0,49)/第7日"第七天"fs50@(-167,-8),#282820)
 *   Rewards     奖励容器(预创建4个单元，setData按rewards数量显示)
 *     Reward x4 奖励单元=Icon+CountText(图标读取全局奖励映射，所有格统一64x64；
 *                普通格：图标水平排列，空间不足允许重叠，奖励文字"名称x数量"排列在下方；
 *                第7日大格：每个奖励一列[图标上+文字下]，多列水平并列，整体在奖励区居中)
 *   ClaimedMask 已领取遮罩(黑色半透明+白色"已领取"文字，盖住整格内容，Claimed状态显示)
 * 底图由父弹窗创建后覆盖(行底图r1/r2/大格item7)，染色：未到=白、今日焦点/今日可签=绿(白字)、已签(非焦点)=灰
 * setData按data.id分支设置两种布局(OnAwake先按普通格建)；点击"今日可签"条目触发回调onClaim(day)；
 * 点击"已签"条目提示当天已经领取(日志)
 */
class PopupSignInItem : public Boo::Component {
public:
    PopupSignInItem(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupSignInItem() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 设置条目数据与领取回调(刷新日/图标/数量/底色)
     * @param data 签到数据
     * @param onClaim 签到回调(点击今日可签条目时触发，参数为签到日1~7)
     */
    void setData(const PopupSignInItemData& data, std::function<void(int)> onClaim);

private:
    enum { kMaxRewardUnits = 4 };  // 预创建奖励单元数

    void _createNodes();
    void _refreshRewards(const char* textColor);
    void _layoutNormalRewards(int count);
    void _layoutSpecialRewards(int count);

    PopupSignInItemData _m_data;           // 条目数据
    std::function<void(int)> _m_onClaim;   // 签到回调

    Boo::Node2D* _m_ndIdText;      // 签到日文字
    Boo::Node2D* _m_ndClaimedMask; // 已领取遮罩(黑色半透明+"已领取"文字，Claimed状态显示)
    Boo::Node2D* _m_ndRewards;     // 奖励容器(下挂4个预创建单元)
    Boo::Node2D* _m_rewardIcons[kMaxRewardUnits]; // 奖励图标节点(按需显示)
    Boo::Node2D* _m_rewardTexts[kMaxRewardUnits]; // 奖励数量文字节点(按需显示)
    Boo::UISprite* _m_sprite;      // 根节点底色精灵
};

REGISTER_COMPONENT(PopupSignInItem, "PopupSignInItem")

#endif // POPUP_SIGNIN_ITEM_H
