#ifndef POPUP_ROLE_H
#define POPUP_ROLE_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <functional>
#include <string>
#include <vector>

namespace Boo {
    class Node;
    class Node2D;
}

/**
 * @brief 角色弹窗组件(占位图版本，纯色块区分层级)
 * 统一弹窗结构：
 *   根节点(组件挂载,720x1600)
 *     Mask        遮罩(默认图+黑色半透明+UIButton点击关闭+事件拦截)
 *     panel       面板(面板本体,尺寸=底板尺寸,挂事件拦截组件)
 *       bg          底板(默认图+米黄,贴合panel,尺寸=panel)
 *         RowMove     信息条1(默认图+淡青)：左移速加成/右攻击加成
 *         RowHp       信息条2(默认图+淡青)：左血量加成/右攻速加成
 *         RoleAnim    角色序列帧动画(待机帧循环,同个人信息,Custom模式无缩放)
 *       TitleBar    标题栏(默认图+深红,中心位于panel上边界,上半部超出panel)
 *         bg          标题栏背景
 *         Title       标题文字"角色"(白色)
 *       BtnClose    关闭按钮(默认图+深灰+X,panel右上角)
 * 布局(panel高711)：标题下50开始内容，行1@y230.5/行2@y157.5(540x60,间隔13)，
 * RoleAnim@y-85.5(300x400)，底部留白70；数值取Player表4个加成字段
 * 显示时mask直接显示,panel 0.15s内scale 0.5->1；关闭时0.15s内1->0.5后隐藏节点
 * 左右翻页按钮(arrow-left/right.png)切换当前角色(循环翻页,写回GameData::playerRoleId)
 */
class PopupRole : public Boo::Component {
public:
    PopupRole(std::string name, Boo::Node* node, std::string uuid = "");
    ~PopupRole() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 显示弹窗(刷新4个加成数值/角色动画,节点已隐藏则激活,panel弹出动画)
     */
    void show();

    /**
     * @brief 关闭弹窗(panel 0.15s内1->0.5后隐藏节点)
     */
    void hide();

    /**
     * @brief 设置角色使用回调(点击使用按钮绑定新角色时触发，参数为角色id)
     */
    void setOnRoleUsed(std::function<void(int)> callback) { _m_onRoleUsed = callback; }

    /**
     * @brief 设置提示回调(解锁金币不足等提示文本，由外部接toast显示)
     */
    void setOnToast(std::function<void(const std::string&)> callback) { _m_onToast = callback; }

    /**
     * @brief 设置角色解锁成功回调(扣完金币碎片成功解锁时触发，参数为角色id，外部刷新金币显示等)
     */
    void setOnRoleUnlocked(std::function<void(int)> callback) { _m_onRoleUnlocked = callback; }

private:
    void _createMask();
    void _createPanel();
    void _createArrowButtons();                                                  // 创建左右翻页按钮
    void _createLockAndUseButton();                                              // 创建锁图标与使用按钮
    void _createUnlockNodes();                                                   // 创建碎片进度与金币消耗节点
    void _switchRole(int dir);                                                   // 翻页切换角色(-1上一个/1下一个,循环,仅浏览)
    void _refreshRoleInfo();                                                     // 刷新加成数值与角色动画
    void _refreshUseButton();                                                    // 刷新按钮状态(使用/已使用/解锁)
    void _refreshLockState();                                                    // 按解锁状态与碎片数量刷新锁/碎片进度/按钮
    void _tryUnlockRole();                                                       // 解锁当前浏览角色(扣金币与碎片)
    void _createBonusRow(Boo::Node2D* parent, const std::string& name, float y,
                         const std::string& labelL, const std::string& labelM, const std::string& labelR); // 创建信息条(三组)
    void _setRowValue(const std::string& rowName, float addL, float addM, float addR); // 刷新一行数值(三组)
    void _buildFrameList(const std::string& base, int count, std::vector<std::string>& out); // 构建序列帧路径
    void _updatePanelAnim(float deltaTime);

    Boo::Node2D* _m_ndMask;       // 遮罩
    Boo::Node2D* _m_ndPanel;      // 面板(其他元素父节点)
    Boo::Node2D* _m_ndBg;         // 面板背景
    Boo::Node2D* _m_ndContent;    // 内容区容器(所有内容挂此节点下)
    Boo::Node2D* _m_ndTitleBar;   // 标题栏
    Boo::Node2D* _m_ndTitle;      // 标题文字
    Boo::Node2D* _m_ndClose;      // 关闭按钮
    Boo::Node2D* _m_ndRowMove;    // 信息条1(移速/攻击加成)
    Boo::Node2D* _m_ndRowHp;      // 信息条2(血量/攻速加成)
    Boo::Node2D* _m_ndArrowLeft;  // 翻页按钮-上一个
    Boo::Node2D* _m_ndArrowRight; // 翻页按钮-下一个
    Boo::Node2D* _m_ndUsedStamp = nullptr;
    bool _m_stampAnimating = false;
    float _m_stampTime = 0;
    Boo::Node2D* _m_ndLock;       // 锁图标(未解锁状态,暂仅显示)
    Boo::Node2D* _m_ndFragInfo;   // 碎片进度(未解锁且碎片不足:碎片图标+已有/需要)
    Boo::Node2D* _m_ndGoldCost;   // 金币消耗(未解锁且碎片足够:金币图标+数量,显示在解锁按钮上方)
    Boo::Node2D* _m_ndBtnUse;     // 使用按钮(使用/已使用/解锁)
    Boo::Node2D* _m_ndBtnUseText; // 使用按钮文字

    int _m_displayRoleId;         // 当前浏览展示的角色id(翻页切换,使用按钮确认绑定)
    bool _m_isUnlockMode;         // 按钮处于解锁模式(未解锁且碎片足够,点击扣金币碎片解锁)

    std::function<void(int)> _m_onRoleUsed;              // 角色使用回调(通知外部刷新头像等)
    std::function<void(const std::string&)> _m_onToast;  // 提示回调(金币不足等，外部接toast)
    std::function<void(int)> _m_onRoleUnlocked;          // 角色解锁成功回调(通知外部刷新金币显示等)

    // panel缩放动画：show 当前->1.0，hide 当前->0.5(结束后隐藏)
    bool _m_isAnimating;          // 动画进行中
    bool _m_isHiding;             // 关闭中(动画结束后隐藏节点)
    float _m_animTime;
    float _m_animDuration;
    float _m_animFromScale;       // 动画起始scale
    float _m_animToScale;         // 动画目标scale
};

REGISTER_COMPONENT(PopupRole, "PopupRole")

#endif // POPUP_ROLE_H
