#ifndef POPUP_TITLE_ITEM_H
#define POPUP_TITLE_ITEM_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <cstdint>
#include <functional>
#include <string>

namespace Boo {
    class Node;
    class Node2D;
    class UISprite;
    class UIBMFontText;
    struct FNodeTouchEvent;
}

/**
 * @brief 称号弹窗列表元素组件(称号弹窗列表内单个称号的显示)
 * 由PopupTitle在列表item内创建：一个节点绑定本组件，设置好尺寸(152x180)
 * 与位置(三列排布)。
 * 节点内容：首个UISprite为item底图(签到item同款行底图,选中态同款绿色染色)；
 * Icon为称号图标(宽=item宽80%正方形,x=0,偏下)；Name为称号名文本(靠下边界)。
 * 其余详细显示(未解锁置灰/锁图标等)待后续在此组件内实现。
 */
class PopupTitleItem : public Boo::Component {
public:
    PopupTitleItem(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupTitleItem() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 设置元素数据(列表激活/刷新时由弹窗调用)
     * 按titleId读Title表刷新图标(borderRes)与名称；
     * 锁定/使用中状态由setLocked/setInUse单独设置
     */
    void setData(int titleId);

    /**
     * @brief 设置点击回调(组件内部监听节点点击事件,点击后触发回调并返回当前称号id)
     */
    void setClickCallback(std::function<void(int)> callback);

    /**
     * @brief 设置选中状态(预览中=绿色染色,同签到item今日焦点;未选中按锁定状态显示)
     */
    void setSelected(bool selected);

    /**
     * @brief 设置锁定状态(未解锁=右上角锁图标+底图偏暗)
     */
    void setLocked(bool locked);

    /**
     * @brief 设置使用中状态(装备中=右上角显示"使用中"文本)
     */
    void setInUse(bool inUse);

    /**
     * @brief 获取当前显示的称号id
     */
    int getTitleId() const { return _m_titleId; }

private:
    void _createNodes();            // 创建节点内容(item底图/称号图标/名称文本/锁/使用中)
    void _refreshDisplay();         // 按选中/锁定/使用中状态刷新底图颜色与右上角显示
    void _registerTouchEvents();    // 注册节点触摸事件(start/move/end)
    void _unregisterTouchEvents();  // 注销节点触摸事件
    void _onTouchStart(Boo::FNodeTouchEvent& event);  // 按下：记录起点
    void _onTouchMove(Boo::FNodeTouchEvent& event);   // 移动：超过阈值视为拖动
    void _onTouchEnd(Boo::FNodeTouchEvent& event);    // 松开：按下且未拖动则触发点击回调

    int _m_titleId;                            // 当前显示的称号id
    bool _m_selected;                          // 选中状态(预览中)
    bool _m_locked;                            // 锁定状态(未解锁)
    bool _m_inUse;                             // 使用中状态(装备中)
    std::function<void(int)> _m_onClick;       // 点击回调(组件内监听点击后触发,返回当前称号id)
    bool _m_isPressed;                         // 是否按下中
    bool _m_isDragMoved;                       // 按下后是否发生拖动(超过阈值,松开不视为点击)
    float _m_touchX;                          // 按下起点x
    float _m_touchY;                          // 按下起点y
    uint64_t _m_touchStartId;                  // 节点触摸按下监听ID
    uint64_t _m_touchMoveId;                   // 节点触摸移动监听ID
    uint64_t _m_touchEndId;                    // 节点触摸抬起监听ID
    float _m_touchOffset;                      // 按下后移动距离(超过阈值视为拖动)
    Boo::UISprite* _m_sprite;                  // item底图(签到item同款,选中绿色染色)
    Boo::UISprite* _m_iconSprite;              // 称号图标(Title表borderRes)
    Boo::UIBMFontText* _m_nameText;            // 称号名文本
    Boo::Node2D* _m_lockNode;                  // 锁图标(未解锁,右上角)
    Boo::UIBMFontText* _m_stateText;           // "使用中"文本(装备中,右上角)
};

REGISTER_COMPONENT(PopupTitleItem, "PopupTitleItem")

#endif // POPUP_TITLE_ITEM_H
