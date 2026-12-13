#ifndef POPUP_WEAPON_ITEM_H
#define POPUP_WEAPON_ITEM_H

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
 * @brief 武器弹窗列表元素组件(武器弹窗列表内单个武器的显示)
 * 由PopupWeapon在列表item内创建：一个节点绑定本组件，设置好尺寸(152x195)
 * 与位置(三列排布)。
 * 节点内容：首个UISprite为item底图(签到item同款行底图)；Bow/Arrow为弓箭
 * 预览(同弹窗预览区:中心重叠+50°朝右上,整体偏上)；Name为武器名(底部)；
 * Lock为锁图标(右上角,未解锁)；State为"使用中"文本(装备中,右上角)。
 * 状态显示与称号item一致：选中(预览中)=绿底、未解锁=暗底+锁、装备中=使用中。
 * 点击监听在组件内部实现(start/move/end+拖动阈值判定)，点击触发回调返回武器id。
 */
class PopupWeaponItem : public Boo::Component {
public:
    PopupWeaponItem(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupWeaponItem() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 设置元素数据(列表激活/刷新时由弹窗调用)：按Weapon表刷新弓箭贴图与名称
     */
    void setData(int weaponId);

    /**
     * @brief 设置点击回调(组件内部监听节点点击事件,点击后触发回调并返回当前武器id)
     */
    void setClickCallback(std::function<void(int)> callback);

    /**
     * @brief 设置选中状态(预览中=绿色染色,同签到item今日焦点;未选中=白色不染色)
     */
    void setSelected(bool selected);

    /**
     * @brief 设置锁定状态(未解锁=偏暗底+右上角锁图标,同称号item)
     */
    void setLocked(bool locked);

    /**
     * @brief 设置使用中状态(装备中=右上角显示"使用中"文本)
     */
    void setInUse(bool inUse);

    /**
     * @brief 获取当前显示的武器id
     */
    int getWeaponId() const { return _m_weaponId; }

private:
    void _createNodes();            // 创建节点内容(item底图/弓箭预览/名称文本/锁/使用中)
    void _refreshDisplay();         // 按选中/锁定/使用中状态刷新底图颜色与右上角显示
    void _registerTouchEvents();    // 注册节点触摸事件(start/move/end)
    void _unregisterTouchEvents();  // 注销节点触摸事件
    void _onTouchStart(Boo::FNodeTouchEvent& event);  // 按下：记录起点
    void _onTouchMove(Boo::FNodeTouchEvent& event);   // 移动：超过阈值视为拖动
    void _onTouchEnd(Boo::FNodeTouchEvent& event);    // 松开：按下且未拖动则触发点击回调

    int _m_weaponId;                           // 当前显示的武器id
    bool _m_selected;                          // 选中状态(预览中)
    bool _m_locked;                            // 锁定状态(未解锁)
    bool _m_inUse;                             // 使用中状态(装备中)
    std::function<void(int)> _m_onClick;       // 点击回调(组件内监听点击后触发,返回当前武器id)
    bool _m_isPressed;                         // 是否按下中
    bool _m_isDragMoved;                       // 按下后是否发生拖动(超过阈值,松开不视为点击)
    float _m_touchX;                           // 按下起点x(世界坐标)
    float _m_touchY;                           // 按下起点y(世界坐标)
    uint64_t _m_touchStartId;                  // 节点触摸按下监听ID
    uint64_t _m_touchMoveId;                   // 节点触摸移动监听ID
    uint64_t _m_touchEndId;                    // 节点触摸抬起监听ID
    float _m_touchOffset;                      // 按下后移动距离(超过阈值视为拖动)
    Boo::UISprite* _m_sprite;                  // item底图(签到item同款,选中绿色染色)
    Boo::Node2D* _m_bowNode;                   // 弓节点(整体偏上,+50°朝右上)
    Boo::UISprite* _m_bowSprite;               // 弓贴图(按Weapon表frameIdleRes刷新)
    Boo::Node2D* _m_arrowNode;                 // 箭节点(与弓同位置同角度)
    Boo::UISprite* _m_arrowSprite;             // 箭贴图(配套技能箭,序列帧技能无单图时隐藏)
    Boo::UIBMFontText* _m_nameText;            // 武器名文本(底部)
    Boo::Node2D* _m_lockNode;                  // 锁图标节点(右上角,未解锁时显示)
    Boo::UIBMFontText* _m_stateText;           // "使用中"文本(装备中,右上角)
};

REGISTER_COMPONENT(PopupWeaponItem, "PopupWeaponItem")

#endif // POPUP_WEAPON_ITEM_H
