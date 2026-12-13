#ifndef POPUP_WEAPON_H
#define POPUP_WEAPON_H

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

class PopupWeaponItem;
struct WeaponConfig;

/**
 * @brief 武器弹窗组件(基础样式同角色弹窗,panel尺寸664x824完全一致)
 * 统一弹窗结构：
 *   根节点(组件挂载,720x1600)
 *     Mask        遮罩(默认图+黑色半透明+UIButton点击关闭+事件拦截)
 *     panel       面板(664x824,挂事件拦截组件)
 *       bg          底板(popup-panel-0.png,尺寸=panel)
 *       TitleBar    标题栏(标题细线+标题文字"武器")
 *       Content     内容区容器(所有内容挂此节点下)
 *         WeaponPreview   武器预览(弓+配套箭,左半区中心(x=-166),朝向右上旋转+50°)
 *         LockTag         未解锁标记(锁图标+未解锁文本,弓箭右侧/信息栏左侧,
 *                         同称号样式,预览未解锁时显示)
 *         OverviewDivider 武器与右侧详情之间的细棕色分隔线，同建筑信息界面
 *         WeaponName      预览武器名(右半信息栏顶部,左对齐x=4)
 *         BonusLabel0..5  加成标签+数值(右半信息栏,两列,仅显示配置非零项,
 *         BonusValue0..5  数值紧挨标签右侧,一行两个加成)
 *         UnlockInfo      属性下方上下两行：碎片、金币持有量/需求，分别显示是否达标
 *         BtnUse          名称行右侧：两项条件均达标才显示“解锁”，已解锁未装备时显示“使用”
 *         ListBg          列表背景(listview节点下层,item同款底图淡沙色)
 *         ListView        列表视口(挂UIListView,垂直滚动)
 *           item          唯一item节点(元素容器,宽高按实际数量重置)
 *             Element0..N 全部武器元素节点(152x195,绑定PopupWeaponItem,
 *                         三列排布；详细显示与点击监听在item组件内实现)
 *       BtnClose    关闭按钮(panel右上角)
 * 布局：标题下左半区为武器预览(按Weapon表frame_idle_res与配套技能箭贴图,高度170按
 * 配表宽高比例算宽度避免拉伸)；右半区为信息栏与两行解锁条件；
 * 再下为列表视口(560x290)，仍可滚动浏览全部武器。
 * 默认打开预览当前装备武器(GlobalData::playerWeaponId)；点击列表元素仅切换预览，
 * 点击"使用"按钮装备(写回weapon_use,触发onWeaponUsed回调)
 * 显示时mask直接显示,panel弹出动画同角色弹窗(0.4s弹性放大/0.15s缩小后隐藏)
 */
class PopupWeapon : public Boo::Component {
public:
    PopupWeapon(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupWeapon() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 显示弹窗(预览重置为当前装备武器,重建列表,panel弹出动画)
     */
    void show();

    /**
     * @brief 关闭弹窗(panel 0.15s内1->0.5后隐藏节点)
     */
    void hide();

    /**
     * @brief 设置武器装备回调(点击列表元素装备成功后触发，参数为武器id，
     * 外部刷新加成记录/战力显示等)
     */
    void setOnWeaponUsed(std::function<void(int)> callback) { _m_onWeaponUsed = callback; }
    void setOnToast(std::function<void(const std::string&)> callback) { _m_onToast = callback; } // 未解锁提示(外部接toast)

private:
    Boo::Node2D* _m_ndUsedStamp = nullptr;
    bool _m_stampAnimating = false;
    float _m_stampTime = 0.0f;
    Boo::Node2D* _m_ndUnlockInfo = nullptr;
    Boo::Node2D* _m_ndBtnUseText = nullptr;
    Boo::Node2D* _m_ndAttributeTag = nullptr;
    void _createAttributeTag();
    void _refreshAttributeTag(const WeaponConfig* config);
    void _createMask();
    void _createPanel();
    void _createBonusEntries();                             // 创建加成信息节点(右半信息栏,两列,标签+数值)
    void _createListView();                                 // 创建列表视口节点+UIListView(唯一item容器)
    Boo::Node2D* _createItemNode();                         // 列表item工厂：创建唯一item节点(元素容器)
    void _rebuildElements();                                // 在item内按实际数量创建元素(三列排布)并重置item宽高
    void _refreshItems();                                   // 刷新全部元素数据(预览/使用中状态)
    void _refreshPreview();                                 // 按当前预览武器刷新预览图/名称/未解锁标记/使用按钮
    void _refreshBonuses(const WeaponConfig* config);       // 刷新加成信息(仅显示配置非零项,一行两个)
    void _previewWeapon(int weaponId);                      // 切换预览武器(点击item,只预览不装备)
    void _useWeapon(int weaponId);                          // 装备武器(写回缓存并刷新,触发回调)
    void _updatePanelAnim(float deltaTime);

    Boo::Node2D* _m_ndMask;       // 遮罩
    Boo::Node2D* _m_ndPanel;      // 面板(其他元素父节点)
    Boo::Node2D* _m_ndBg;         // 面板背景
    Boo::Node2D* _m_ndContent;    // 内容区容器(所有内容挂此节点下)
    Boo::Node2D* _m_ndTitleBar;   // 标题栏
    Boo::Node2D* _m_ndTitle;      // 标题文字
    Boo::Node2D* _m_ndClose;      // 关闭按钮
    Boo::Node2D* _m_ndPreviewWeapon;  // 预览-弓(按武器配表比例定尺寸,左半区中心)
    Boo::Node2D* _m_ndPreviewArrow;   // 预览-配套技能箭(与弓同位置同角度)
    Boo::Node2D* _m_ndLockTag;        // 未解锁标记(锁图标+未解锁文本,弓箭右侧/信息栏左侧)
    Boo::Node2D* _m_ndWeaponName;     // 预览武器名文本(右半信息栏顶部,左对齐x=0)
    std::vector<Boo::Node2D*> _m_ndBonusLabels;  // 加成标签节点(右半信息栏,两列)
    std::vector<Boo::Node2D*> _m_ndBonusValues;  // 加成数值节点(紧挨标签右侧)
    Boo::Node2D* _m_ndBtnUse;         // 条件全部满足时解锁；已解锁但未装备时使用
    Boo::Node2D* _m_ndListView;       // 列表视口节点
    Boo::Node2D* _m_ndItemRow;        // 列表唯一item节点(元素容器)

    Boo::UIListView* _m_listView;               // 列表组件
    std::vector<PopupWeaponItem*> _m_items;     // 全部列表元素组件(三列排布于item内)

    int _m_previewWeaponId;       // 当前预览的武器id(默认打开=当前装备)

    std::function<void(int)> _m_onWeaponUsed;   // 武器装备回调(通知外部刷新加成/战力)
    std::function<void(const std::string&)> _m_onToast;       // 提示回调(未解锁提示，外部接toast)

    // panel缩放动画：show 当前->1.0，hide 当前->0.5(结束后隐藏)
    bool _m_isAnimating;          // 动画进行中
    bool _m_isHiding;             // 关闭中(动画结束后隐藏节点)
    float _m_animTime;
    float _m_animDuration;
    float _m_animFromScale;       // 动画起始scale
    float _m_animToScale;         // 动画目标scale
};

REGISTER_COMPONENT(PopupWeapon, "PopupWeapon")

#endif // POPUP_WEAPON_H
