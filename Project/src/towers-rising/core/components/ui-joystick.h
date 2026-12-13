#pragma once
#include <string>
#include <cstdint>
#include <functional>
#include "core/component/component.h"
#include "core/component/component-register.h"
#include "core/input/input-type.h"

namespace Boo
{
    class Node2D;

    /**
     * @brief 虚拟摇杆组件
     * 绑定在触摸区域节点上(可为全屏节点)，摇杆头与底盘作为其子节点(或子孙节点)，
     * 监听绑定节点的触摸事件：
     *  - 按下时底盘(setBaseNode指定)移动到按下位置，摇杆头回中；
     *  - 拖动时根据触摸位置相对底盘中心的偏移移动摇杆头，偏移被钳制在最大半径内；
     *  - 松开时底盘返回绑定时的初始位置，摇杆头回中，方向归零。
     * 摇杆作为独立存在，通过 setOnChanged 回调输出状态，
     * 移动时触发(active=true)，松开时触发(active=false,方向归零)。
     */
    class UIJoystick : public Component
    {
    public:
        UIJoystick(std::string name, Node *node, std::string uuid = "");
        void OnAwake() override;
        void OnEnable() override;
        void Update(float deltaTime) override;
        void LateUpdate(float deltaTime) override;
        void OnDisable() override;
        void OnDestroy() override;
        ~UIJoystick() override;

        /**
         * @brief 设置摇杆头节点名称(在绑定节点子孙中查找，默认"knob")
         */
        void setKnobNode(std::string childName);

        /**
         * @brief 设置底盘节点名称(在绑定节点子孙中查找)，
         *        按下时底盘移动到按下位置，方向偏移以底盘中心为原点
         */
        void setBaseNode(std::string childName);

        /**
         * @brief 设置摇杆头可移动的最大半径(像素，本地坐标系)，
         *        绑定节点非摇杆底盘时必须显式设置
         */
        void setMaxDistance(float maxDistance);

        /**
         * @brief 设置状态变化回调(移动时触发，松开时触发)
         * @param offsetX 方向X(-1~1，右为正；松开为0)
         * @param offsetY 方向Y(-1~1，上为正；松开为0)
         */
        void setOnChanged(std::function<void(float offsetX, float offsetY)> callback);

        /**
         * @brief 当前方向X分量(-1~1，右为正)
         */
        float getOffsetX();

        /**
         * @brief 当前方向Y分量(-1~1，上为正)
         */
        float getOffsetY();

        /**
         * @brief 当前推杆幅值(0~1，摇杆处于中心时为0)
         */
        float getMagnitude();

        /**
         * @brief 摇杆是否正在被操作(按住)
         */
        bool isActive();

        // 面板打开时模拟抬手，归零方向并恢复摇杆位置。
        void release();

    private:
        Node2D *_node2d;
        Node2D *_knobNode;
        std::string _knobChildName;
        Node2D *_baseNode;           // 底盘节点(按下时移动到触摸点，可为空)
        std::string _baseChildName;
        float _baseInitialX = 0.0f;
        float _baseInitialY = 0.0f;
        float _baseInitialZ = 0.0f;
        bool _hasBaseInitialPosition = false;

        float _maxDistance;   // 摇杆头最大偏移半径
        float _offsetX;       // 当前方向X(-1~1)
        float _offsetY;       // 当前方向Y(-1~1)
        float _magnitude;     // 当前幅值(0~1)
        bool _isDragging;

        std::function<void(float offsetX, float offsetY)> _onChanged; // 状态变化回调

        uint64_t _touchStartID = 0;
        uint64_t _touchMoveID = 0;
        uint64_t _touchEndID = 0;

        void _registerTouchEvents();
        void _unregisterTouchEvents();
        void _onTouchStart(FNodeTouchEvent &event);
        void _onTouchMove(FNodeTouchEvent &event);
        void _onTouchEnd(FNodeTouchEvent &event);
        void _captureBasePosition();
        void _reset(bool notify);

        /**
         * @brief 根据触摸位置(绑定节点本地坐标系)更新摇杆方向与摇杆头位置
         */
        void _update(float localX, float localY);

        /**
         * @brief 在节点子孙中按名称查找Node2D子节点
         */
        Node2D *_findDescendant(Node *node, const std::string &name);
    };

    REGISTER_COMPONENT(UIJoystick, "UIJoystick")
}
