#ifndef UI_TOAST_H
#define UI_TOAST_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>
#include <vector>

namespace Boo {
    class Node;
    class Node2D;
}

/**
 * @brief 普通信息提示组件(公用，节点常显，提示条目按需创建)
 * 提示节点结构(showTips按需创建，节点池复用，只切换显示/隐藏不从场景移除)：
 *   根节点(组件挂载,常显)
 *     tip         提示条目(520x45,x=0,第一条y=150,新的接着上一条往下间隔5排列)
 *       Mask        黑色半透明遮罩(520x45,alpha 0.8)
 *       Text        提示文本(白色,ink字库)
 * 每条提示存在1秒，到期隐藏进可用池；池取用优先，空则新建；
 * 有到期后下方条目以0.15s平滑上移(smoothstep)到新位置
 */
class UIToast : public Boo::Component {
public:
    UIToast(std::string name, Boo::Node* node, std::string uuid = "");
    ~UIToast() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 显示一条提示(从可用池取节点或新建，挂到显示数组末尾，1秒后自动到期回收)
     * @param text 提示文本
     */
    void showTips(const std::string& text);

private:
    struct FTipItem {
        Boo::Node2D* node;    // 提示节点
        float liveTime;       // 剩余存在时间(秒)
        float targetY;        // 布局目标y(位移动画终值)
        float moveFromY;      // 位移动画起始y
        float moveTime;       // 位移已用时间(秒)，<0表示无位移动画
    };

    Boo::Node2D* _createTipNode();  // 新建提示节点(含Mask+Text，初始为隐藏)
    Boo::Node2D* _acquireTipNode(); // 优先从可用池取，池空则新建
    void _relayout();               // 按显示数组顺序重排(y=150-i*50)

    std::vector<FTipItem> _m_showItems;     // 当前显示数组(头部=最早=最上)
    std::vector<Boo::Node2D*> _m_poolNodes; // 可用池(已隐藏待复用)
};

REGISTER_COMPONENT(UIToast, "UIToast")

#endif // UI_TOAST_H
