#ifndef POPUP_TITLE_H
#define POPUP_TITLE_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <functional>
#include <string>
#include <vector>

namespace Boo {
    class Node;
    class Node2D;
    class UIListView;
}

class PopupTitleItem;

/**
 * @brief 称号弹窗组件(布局同武器弹窗,panel尺寸664x824与角色弹窗完全一致,
 * 由个人信息弹窗点击头像打开)
 * 统一弹窗结构：
 *   根节点(组件挂载,720x1600)
 *     Mask        遮罩(默认图+黑色半透明+UIButton点击关闭+事件拦截)
 *     panel       面板(664x824,挂事件拦截组件)
 *       bg          底板(popup-panel-0.png,尺寸=panel)
 *       TitleBar    标题栏(标题细线+标题文字"称号")
 *       Content     内容区容器(所有内容挂此节点下)
 *         TitleBorder     当前使用称号对应的头像框(110x110)
 *         TitleName       当前使用称号名(预览正下方)
 *         ListView        列表视口(挂UIListView,垂直滚动)
 *           item          唯一item节点(元素容器,宽高按实际数量重置)
 *             Element0..N 全部称号元素节点(290x125,绑定PopupTitleItem,
 *                         两列排布；详细显示在item组件内实现)
 *       BtnClose    关闭按钮(panel右上角)
 * 布局：标题下为当前装备称号(头像框110x110@y185+名称fs40@y88)；
 * 再下为列表视口(600x390)
 * 点击列表元素：已解锁装备该称号(GlobalData::equipTitle,触发onTitleEquipped
 * 回调)，未解锁提示"称号未解锁"(onToast回调)
 * 显示时mask直接显示,panel弹出动画同角色弹窗
 */
class PopupTitle : public Boo::Component {
public:
    PopupTitle(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupTitle() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 显示弹窗(刷新当前称号与列表,panel弹出动画)
     */
    void show();

    /**
     * @brief 关闭弹窗(panel 0.15s内1->0.5后隐藏节点)
     */
    void hide();

    /**
     * @brief 设置称号装备回调(点击已解锁元素装备成功后触发，参数为称号id，
     * 外部刷新个人信息弹窗/主页头像边框等)
     */
    void setOnTitleEquipped(std::function<void(int)> callback) { _m_onTitleEquipped = callback; }

    /**
     * @brief 设置提示回调(点击未解锁称号的提示文本，由外部接toast显示)
     */
    void setOnToast(std::function<void(const std::string&)> callback) { _m_onToast = callback; }

private:
    void _createMask();
    void _createPanel();
    void _createListView();                                 // 创建列表视口节点+UIListView(唯一item容器)
    Boo::Node2D* _createItemNode();                         // 列表item工厂：创建唯一item节点(元素容器)
    void _rebuildElements();                                // 在item内按实际数量创建元素(三列排布)并重置item宽高
    void _refreshItems();                                   // 刷新全部元素数据(预览/锁定/使用中状态)
    void _refreshCurrent();                                 // 按预览称号刷新预览区(头像框+名称+锁/使用按钮)
    void _previewTitle(int titleId);                        // 切换预览称号(点击item,解锁与否都可预览)
    void _equipTitle(int titleId);                          // 装备称号(已解锁时写回并刷新,触发回调)
    void _updatePanelAnim(float deltaTime);

    Boo::Node2D* _m_ndMask;       // 遮罩
    Boo::Node2D* _m_ndPanel;      // 面板(其他元素父节点)
    Boo::Node2D* _m_ndBg;         // 面板背景
    Boo::Node2D* _m_ndContent;    // 内容区容器(所有内容挂此节点下)
    Boo::Node2D* _m_ndTitleBar;   // 标题栏
    Boo::Node2D* _m_ndTitle;      // 标题文字
    Boo::Node2D* _m_ndClose;      // 关闭按钮
    Boo::Node2D* _m_ndTitleBorder;    // 当前称号头像框
    Boo::Node2D* _m_ndTitleName;      // 当前称号名文本
    Boo::Node2D* _m_ndLockTag;        // 未解锁标记(锁图标+未解锁文本,预览区右侧上边界)
    Boo::Node2D* _m_ndBtnUse;         // 使用按钮(预览已解锁且未使用时显示,预览区右侧下边界)

    int _m_previewTitleId;            // 当前预览称号id(点击item切换,show时默认为装备称号)
    Boo::Node2D* _m_ndListView;       // 列表视口节点
    Boo::Node2D* _m_ndItemRow;        // 列表唯一item节点(元素容器)

    Boo::UIListView* _m_listView;               // 列表组件
    std::vector<PopupTitleItem*> _m_items;      // 全部列表元素组件(两列排布于item内)

    std::function<void(int)> _m_onTitleEquipped;              // 称号装备回调(通知外部刷新边框)
    std::function<void(const std::string&)> _m_onToast;       // 提示回调(未解锁提示，外部接toast)

    // panel缩放动画：show 当前->1.0，hide 当前->0.5(结束后隐藏)
    bool _m_isAnimating;          // 动画进行中
    bool _m_isHiding;             // 关闭中(动画结束后隐藏节点)
    float _m_animTime;
    float _m_animDuration;
    float _m_animFromScale;       // 动画起始scale
    float _m_animToScale;         // 动画目标scale
};

REGISTER_COMPONENT(PopupTitle, "PopupTitle")

#endif // POPUP_TITLE_H
