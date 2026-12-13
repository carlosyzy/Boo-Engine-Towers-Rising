#ifndef HOME_MAP_H
#define HOME_MAP_H
#include "core/component/component.h"
#include "core/component/component-register.h"
#include <string>
#include <cstdint>
#include <functional>
#include <unordered_map>

namespace Boo {
    class Node;
    class Node2D;
    class UISprite;
    class UIBMFontText;
}

class HomeMap : public Boo::Component {
public:
    HomeMap(std::string name, Boo::Node* node, std::string uuid = "");
    ~HomeMap() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    // 设置家园等级
    void setHomeLevel(int level);
    int getHomeLevel() const { return _m_homeLevel; }

    // 设置各元素等级
    void setWillowLevel(int level);
    void setAppleTreeLevel(int level);
    void setWalnutLevel(int level);
    void setBambooLevel(int level);
    void setFarmLevel(int level);
    void setKitchenLevel(int level);
    void setWarriorCampLevel(int level);
    void setArcherCampLevel(int level);

    // 设置各元素解锁状态
    void setWillowUnlocked();
    void setAppleTreeUnlocked();
    void setWalnutUnlocked();
    void setBambooUnlocked();
    void setFarmUnlocked();
    void setKitchenUnlocked();
    void setWarriorCampUnlocked();
    void setArcherCampUnlocked();

    // 设置各元素升级图标显示状态
    void setHomeUpgradeVisible(bool visible);
    void setWillowUpgradeVisible(bool visible);
    void setAppleTreeUpgradeVisible(bool visible);
    void setWalnutUpgradeVisible(bool visible);
    void setBambooUpgradeVisible(bool visible);
    void setFarmUpgradeVisible(bool visible);
    void setKitchenUpgradeVisible(bool visible);
    void setWarriorCampUpgradeVisible(bool visible);
    void setArcherCampUpgradeVisible(bool visible);

    // 获取元素节点(元素名如"Home"/"Farm"，无效名称返回nullptr)
    Boo::Node2D* getElementNode(const std::string& name);

    // 刷新金币气泡：按当前可领数量切换显示并更新数字(可领>0显示，否则隐藏)
    void refreshCoins();
    void refreshUpgradeHints(); // 统一按玩家等级、建筑等级及金币刷新提示

    // 在元素位置播放升级特效(特效节点挂在map节点下，位置与元素节点同步)
    // middleCall: 动画播放到一半时触发
    void playUpgradeEffect(const std::string& name, std::function<void()> middleCall = nullptr);

    // 获取各元素等级
    int getWillowLevel() const { return _m_willowLevel; }
    int getAppleTreeLevel() const { return _m_appleTreeLevel; }
    int getWalnutLevel() const { return _m_walnutLevel; }
    int getBambooLevel() const { return _m_bambooLevel; }
    int getFarmLevel() const { return _m_farmLevel; }
    int getKitchenLevel() const { return _m_kitchenLevel; }
    int getWarriorCampLevel() const { return _m_warriorCampLevel; }
    int getArcherCampLevel() const { return _m_archerCampLevel; }

private:
    void _createBackground();
    void _createMaps();
    void _createPlates();
    void _createUpgrades();
    void _createCoins();
    Boo::Node2D* _createPlate(const std::string& name, const std::string& title);
    Boo::Node2D* _createUpgrade();
    Boo::Node2D* _createCoin(const std::string& name);
    Boo::Node2D* _getCoinNode(const std::string& name);   // 元素名对应金币气泡节点
    void _updateCoinPosition(const std::string& name);    // 气泡同步到元素顶部(随元素等级查表偏移)
    void _showCoinGain(const std::string& name, int amount);
    void _updateCoinGains(float deltaTime);
    // 气泡中心相对元素中心的y偏移(按元素等级查表，等级越顶越高)
    static float _coinBubbleOffset(const std::string& name, int level);
    void _setTexture(Boo::Node2D* node, const std::string& elementName, int level);
    void _setHomeLayout(int level);
    void _setLayoutTransfrom(Boo::Node2D* node, float x, float y, float width, float height);
    void _setPlateTransfrom(Boo::Node2D* node, float x, float y);
    void _setUpgradeTransfrom(Boo::Node2D* node, float x, float y);
    void _updatePlateLevelText(Boo::Node2D* plate, int level);
    void _registerTouchEvents();
    void _unregisterTouchEvents();

    // 地图元素节点（按layout.json children顺序）
    Boo::Node2D* _m_ndElements;     // 元素容器父节点(所有建筑/铭牌/升级图标的父节点，整体上移70)
    Boo::Node2D* _m_ndWillow;       // 柳树
    Boo::Node2D* _m_ndWallB;        // 墙-后
    Boo::Node2D* _m_ndAppleTree;    // 苹果树
    Boo::Node2D* _m_ndWalnut;       // 核桃树
    Boo::Node2D* _m_ndFarm;         // 农场
    Boo::Node2D* _m_ndMain;         // 主屋
    Boo::Node2D* _m_ndBamboo;       // 竹林
    Boo::Node2D* _m_ndKitchen;      // 厨房
    Boo::Node2D* _m_ndWallF;        // 墙-前
    Boo::Node2D* _m_ndWarriorCamp;  // 战士营
    Boo::Node2D* _m_ndArcherCamp;   // 弓箭营地

    // 铭牌节点
    Boo::Node2D* _m_ndHomePlate;
    Boo::Node2D* _m_ndWillowPlate;
    Boo::Node2D* _m_ndAppleTreePlate;
    Boo::Node2D* _m_ndWalnutPlate;
    Boo::Node2D* _m_ndBambooPlate;
    Boo::Node2D* _m_ndFarmPlate;
    Boo::Node2D* _m_ndKitchenPlate;

    // 升级图标节点（地图子节点，位置在铭牌右上角）
    Boo::Node2D* _m_ndHomeUpgrade;
    Boo::Node2D* _m_ndWillowUpgrade;
    Boo::Node2D* _m_ndAppleTreeUpgrade;
    Boo::Node2D* _m_ndWalnutUpgrade;
    Boo::Node2D* _m_ndBambooUpgrade;
    Boo::Node2D* _m_ndFarmUpgrade;
    Boo::Node2D* _m_ndKitchenUpgrade;
    Boo::Node2D* _m_ndWarriorCampUpgrade;
    Boo::Node2D* _m_ndArcherCampUpgrade;

    // 金币气泡节点（地图子节点，位置在元素顶部非透明区域上方，点击领取）
    Boo::Node2D* _m_ndHomeCoin;
    Boo::Node2D* _m_ndWillowCoin;
    Boo::Node2D* _m_ndAppleTreeCoin;
    Boo::Node2D* _m_ndWalnutCoin;
    Boo::Node2D* _m_ndBambooCoin;
    Boo::Node2D* _m_ndFarmCoin;
    Boo::Node2D* _m_ndKitchenCoin;
    float _m_coinTimer;             // 气泡刷新计时(每1秒刷新一次可领数量)
    float _m_coinBobTime;           // 气泡浮动动画累计时间
    struct CoinGain {
        int count = 0;
        Boo::Node2D* node = nullptr;
        Boo::UISprite* icon = nullptr;
        Boo::UIBMFontText* text = nullptr;
        float elapsed = 0.0f;
    };
    // 每栋建筑复用一个飘字节点；与气泡同级，领取隐藏气泡后仍能播放完毕。
    std::unordered_map<std::string, CoinGain> _m_coinGains;

    // 家园等级
    int _m_homeLevel;

    // 各元素等级
    int _m_willowLevel;
    int _m_appleTreeLevel;
    int _m_walnutLevel;
    int _m_mainLevel;
    int _m_bambooLevel;
    int _m_farmLevel;
    int _m_kitchenLevel;
    int _m_warriorCampLevel;
    int _m_archerCampLevel;

    // 拖拽相关
    bool _m_isDragging;             // 是否正在拖拽
    float _m_touchStartX;           // 触摸起始X坐标
    float _m_touchStartY;           // 触摸起始Y坐标
    float _m_mapStartX;             // 拖拽开始时地图X坐标
    float _m_mapStartY;             // 拖拽开始时地图Y坐标
    float _m_dragMinX;             // X轴拖拽下限（像素）
    float _m_dragMaxX;             // X轴拖拽上限（像素）
    float _m_dragLimitY;           // Y轴拖拽限制范围（±像素）
    uint64_t _m_touchStartId;       // 触摸开始事件ID
    uint64_t _m_touchMoveId;        // 触摸移动事件ID
    uint64_t _m_touchEndId;         // 触摸结束事件ID
};

REGISTER_COMPONENT(HomeMap, "HomeMap")

#endif // HOME_MAP_H
