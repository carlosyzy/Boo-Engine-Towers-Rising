#ifndef GAME_UI_ADDITION_SELECT_ITEM_H
#define GAME_UI_ADDITION_SELECT_ITEM_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>
#include <vector>
#include <functional>

namespace Boo {
    class Node;
    class Node2D;
    class UIBMFontText;
}

/**
 * @brief 加成选择选项卡片组件
 * 绑定在UIGameAdditionSelect创建的选项卡片节点上(节点已带底板图)：
 *  - 图标滚动(IconScroll)：三个图标槽从上到下排布(UIMask裁剪只露中间聚焦格)，
 *    内容向下无限循环滚动，最终停在预定选项上（技能滚三个技能，属性滚目标及另两种属性）；
 *    越格时中间刚好对齐聚焦位，此时刷新上下两个不可见槽的内容与名字
 *  - 名字(Text)：不滚动，跟随中间聚焦图标实时刷新
 */
class UIGameAdditionSelectItem : public Boo::Component {
public:
    UIGameAdditionSelectItem(std::string name, Boo::Node* node, std::string uuid = "");
    ~UIGameAdditionSelectItem() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 设置选项数据并启动图标滚动
     * @param optionId 本卡片最终停留的选项id
     * @param candidateIds 候选id序列（独立的三个滚动图标）
     * @param cardIndex 卡片序号(0起)：决定滚动启动延迟，三张卡错峰依次滚动停止
     */
    void setData(int optionId, const std::vector<int>& candidateIds, int cardIndex = 0);

    /**
     * @brief 设置卡片点击回调(内部挂UIButton，点击时转发给父级做单选管理)
     */
    void setOnClick(std::function<void(UIGameAdditionSelectItem* item)> onClick) { _m_onClick = onClick; }

    /**
     * @brief 选中态显示(显示深红描边；scaleUp=true时卡片放大10%)
     * @param selected 是否选中
     * @param scaleUp 选中时是否放大(默认选中第一张时不放大)
     */
    void setSelected(bool selected, bool scaleUp = true);

    bool isSelected() const { return _m_selected; }

    // 滚动是否进行中(含错峰启动延迟期间)，滚动未结束前卡片不可点击
    bool isScrolling() const { return _m_scrolling; }

    int getOptionId() const { return _m_optionId; }

private:
    void _createNodes();              // 创建图标滚动容器(3槽)与名字节点
    void _startScroll();              // 计算滚动参数(随机起点/圈数/步数)并启动
    void _updateScroll(float deltaTime); // 滚动推进：错峰延迟+越格重排+末格减速+停止
    void _arrangeSlots();             // 按当前聚焦重排三槽显示的候选内容
    void _updateSlotPositions();      // 槽位y = 基础槽位y - 格内偏移(内容整体下移)
    void _refreshSlotIcon(int slot);  // 刷新槽位图标贴图(无图候选跳过)
    void _refreshName();              // 名字刷新为当前聚焦候选名
    std::string _candidateIcon(int candidateIdx) const; // 候选图标路径(序列帧取首帧)
    std::string _candidateName(int candidateIdx) const; // 候选名

    // 选项数据
    int _m_optionId;                 // 最终停留的选项id
    std::vector<int> _m_candidates;  // 候选id序列(滚动内容)

    // 节点
    Boo::Node2D* _m_ndIconScroll;    // 图标滚动容器(UIMask裁剪，只露中间格)
    Boo::Node2D* _m_ndSlots[3];      // 图标槽：0=上 1=中(聚焦) 2=下
    Boo::Node2D* _m_ndSelectFrame;   // 选中态深红描边(默认隐藏)
    Boo::UIBMFontText* _m_valueText = nullptr;
    Boo::UIBMFontText* _m_descriptionText = nullptr;
    Boo::UIBMFontText* _m_kindText = nullptr;
    Boo::UIBMFontText* _m_nameText;  // 名字文本(不滚动)

    // 滚动状态
    bool _m_scrolling;               // 是否滚动中
    float _m_startDelay;             // 启动延迟(错峰)：倒计时结束才开始滚动
    int _m_focusIdx;                 // 中间聚焦的候选索引
    float _m_offset;                 // 格内偏移[0,格距)，内容向下移动量
    int _m_stepsLeft;                // 剩余越格次数(1=末格减速，0=停止对齐)
    int _m_slotCandidate[3];         // 各槽当前显示的候选索引
    int _m_nameShownIdx;             // 名字当前显示的候选索引(缓存，变化才setText)

    // 选中状态
    bool _m_selected;                                            // 是否选中
    std::function<void(UIGameAdditionSelectItem*)> _m_onClick;   // 点击回调(父级单选管理)
};

REGISTER_COMPONENT(UIGameAdditionSelectItem, "UIGameAdditionSelectItem")

#endif // GAME_UI_ADDITION_SELECT_ITEM_H
