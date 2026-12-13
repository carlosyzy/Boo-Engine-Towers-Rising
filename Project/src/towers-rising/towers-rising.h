#ifndef TOWERS_RISING_H
#define TOWERS_RISING_H

namespace Boo {
    class Scene;
}

class TowersRising {
public:
    TowersRising();
    ~TowersRising();

    /**
     * @brief 获取全局唯一实例(构造函数中赋值)
     */
    static TowersRising* getInstance();

    void init();
    void destroy();
    void openLoadScene();

    /**
     * @brief 打开home场景
     */
    void openHomeScene();

    /**
     * @brief 打开game场景(切换到战斗场景)
     */
    void openGameScene();

private:
    static TowersRising* s_instance;
};

#endif // TOWERS_RISING_H
