#ifndef GAME_UI_ADDITION_SELECT_H
#define GAME_UI_ADDITION_SELECT_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include <string>
#include <vector>
#include <functional>

namespace Boo {
    class Node;
    class Node2D;
}

class UIGameAdditionSelectItem;

/**
 * @brief Game场景加成选择UI组件
 * 由GameUI::showAdditionSelect创建的全屏节点绑定(节点已带事件拦截)，
 * 用于第二波至最后一波开始前的混合加成选择；开局Buff使用独立横向卷轴，
 * 确认后开启当前回合刷怪：
 *  - Mask：720x1600黑色半透明遮罩
 *  - Panel：卷轴底板图(600x792，内含标题/选项卡片/确认按钮)
 *  - 选项卡片：底板图180x440，只显示技能/加成名称，不显示数值
 *  - BtnConfirm：确认按钮图(442x116，图片自带文字)，点击触发确认回调并销毁本界面
 */
class UIGameAdditionSelect : public Boo::Component {
public:
    UIGameAdditionSelect(std::string name, Boo::Node* node, std::string uuid = "");
    ~UIGameAdditionSelect() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 设置确认回调(按钮点击后触发，随后销毁本界面)
     * @param onConfirm 参数为当前选中卡片的选项id
     */
    void setOnConfirm(std::function<void(int selectedId)> onConfirm) { _m_onConfirm = onConfirm; }

    /**
     * @brief 设置选项数据并创建选项卡片
     * (addComponent后调用，此时OnAwake已建好基础节点，卡片依赖本数据才能创建)
     * @param optionIds 选项id列表（技能或EAdditionId），面板不展示数值
     */
    void setOptions(const std::vector<int>& optionIds);

private:
    void _createNodes();        // 创建mask/panel/标题/确认按钮节点(不依赖选项数据)
    void _createOptionCards();  // 创建选项卡片(依赖选项数据，setOptions时调用)
    void _selectItem(UIGameAdditionSelectItem* item); // 单选：取消其他卡片选中，选中目标
    void _onConfirmClick();     // 确认按钮点击：标记确认，Update中触发回调并销毁

    Boo::Node2D* _m_ndMask;       // 遮罩节点
    Boo::Node2D* _m_ndPanel;      // 内容显示节点
    Boo::Node2D* _m_ndBtnConfirm; // 确认按钮节点
    Boo::UIBMFontText* _m_titleText; // 标题文本(setOptions时刷新文案)

    std::vector<int> _m_optionIds;       // 选项id列表
    std::function<void(int selectedId)> _m_onConfirm; // 确认回调(参数为选中选项id)
    bool _m_confirmed;  // 是否已点击确认(Update中消费，防止按钮回调内销毁节点)
    bool _m_waitScroll; // 等待全部卡片滚动结束(期间无选中态/描述/确认按钮)

    std::vector<UIGameAdditionSelectItem*> _m_items; // 选项卡片组件列表
    int _m_selectedIdx; // 当前选中卡片下标
};

REGISTER_COMPONENT(UIGameAdditionSelect, "UIGameAdditionSelect")

#endif // GAME_UI_ADDITION_SELECT_H
