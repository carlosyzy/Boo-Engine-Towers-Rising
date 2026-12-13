#include "ui-joystick.h"
#include "core/scene/node-2d.h"
#include "boo.h"
#include "log.h"
#include <cmath>

namespace Boo
{
    UIJoystick::UIJoystick(std::string name, Node *node, std::string uuid)
        : Component(name, node, uuid)
        , _node2d(nullptr)
        , _knobNode(nullptr)
        , _knobChildName("knob")
        , _baseNode(nullptr)
        , _baseChildName("")
        , _maxDistance(0.0f)
        , _offsetX(0.0f)
        , _offsetY(0.0f)
        , _magnitude(0.0f)
        , _isDragging(false)
    {
        _layer = EComponentLayer::Layer2D;
    }

    UIJoystick::~UIJoystick()
    {
        this->_node2d = nullptr;
        this->_knobNode = nullptr;
        this->_baseNode = nullptr;
    }

    void UIJoystick::OnAwake()
    {
        _node2d = dynamic_cast<Node2D *>(_node);

        if (_node && !_knobChildName.empty())
        {
            _knobNode = _findDescendant(_node, _knobChildName);
        }

        if (_node && !_baseChildName.empty())
        {
            _baseNode = _findDescendant(_node, _baseChildName);
            _captureBasePosition();
        }

        // 未显式设置最大半径时，按绑定节点 min(宽,高)/2 * 0.8 计算
        if (_maxDistance <= 0.0f && _node2d)
        {
            const Size &size = _node2d->getSize();
            float half = (size.getWidth() < size.getHeight()) ? size.getWidth() : size.getHeight();
            _maxDistance = half * 0.5f * 0.8f;
        }
    }

    void UIJoystick::OnEnable()
    {
        _registerTouchEvents();
    }

    void UIJoystick::Update(float deltaTime)
    {
    }

    void UIJoystick::LateUpdate(float deltaTime)
    {
    }

    void UIJoystick::OnDisable()
    {
        _unregisterTouchEvents();
        _reset(true);
    }

    void UIJoystick::OnDestroy()
    {
        _unregisterTouchEvents();
        _isDragging = false;

        // 销毁时清除回调
        _onChanged = nullptr;
    }

    void UIJoystick::setKnobNode(std::string childName)
    {
        _knobChildName = childName;

        if (_node && !childName.empty())
        {
            _knobNode = _findDescendant(_node, childName);
        }
    }

    void UIJoystick::setBaseNode(std::string childName)
    {
        _baseChildName = childName;
        Node2D* base = _node && !childName.empty() ? _findDescendant(_node, childName) : nullptr;
        if (base != _baseNode)
        {
            _baseNode = base;
            _hasBaseInitialPosition = false;
            _captureBasePosition();
        }
    }

    void UIJoystick::_captureBasePosition()
    {
        if (!_baseNode || _hasBaseInitialPosition) return;
        const Vec3& position = _baseNode->getPosition();
        _baseInitialX = position.getX();
        _baseInitialY = position.getY();
        _baseInitialZ = position.getZ();
        _hasBaseInitialPosition = true;
    }

    void UIJoystick::setMaxDistance(float maxDistance)
    {
        _maxDistance = maxDistance;
    }

    void UIJoystick::setOnChanged(std::function<void(float offsetX, float offsetY)> callback)
    {
        _onChanged = callback;
    }

    float UIJoystick::getOffsetX()
    {
        return _offsetX;
    }

    float UIJoystick::getOffsetY()
    {
        return _offsetY;
    }

    float UIJoystick::getMagnitude()
    {
        return _magnitude;
    }

    bool UIJoystick::isActive()
    {
        return _isDragging;
    }

    void UIJoystick::_registerTouchEvents()
    {
        if (!_node2d)
        {
            return;
        }

        _touchStartID = input->onNodeTouchStart(_node2d, [this](FNodeTouchEvent &event)
                                                { this->_onTouchStart(event); },this, true);
        _touchMoveID = input->onNodeTouchMove(_node2d, [this](FNodeTouchEvent &event)
                                              { this->_onTouchMove(event); },this, true);
        _touchEndID = input->onNodeTouchEnd(_node2d, [this](FNodeTouchEvent &event)
                                            { this->_onTouchEnd(event); },this, true);
    }

    void UIJoystick::_unregisterTouchEvents()
    {
        if (_node2d)
        {
            if (_touchStartID != 0)
            {
                input->offNodeTouch(_node2d, _touchStartID);
                _touchStartID = 0;
            }
            if (_touchMoveID != 0)
            {
                input->offNodeTouch(_node2d, _touchMoveID);
                _touchMoveID = 0;
            }
            if (_touchEndID != 0)
            {
                input->offNodeTouch(_node2d, _touchEndID);
                _touchEndID = 0;
            }
        }
    }

    void UIJoystick::_onTouchStart(FNodeTouchEvent &event)
    {
        _isDragging = true;
        // 底盘移动到按下位置(绑定节点本地坐标系)，摇杆头随_update回中
        if (_baseNode)
        {
            _captureBasePosition();
            const Vec3 &pos = _baseNode->getPosition();
            _baseNode->setPosition(event.x, event.y, pos.getZ());
        }
        // event.x/event.y 为绑定节点本地坐标系
        _update(event.x, event.y);
    }

    void UIJoystick::_onTouchMove(FNodeTouchEvent &event)
    {
        if (!_isDragging)
        {
            return;
        }
        _update(event.x, event.y);
    }

    void UIJoystick::release()
    {
        _reset(true);
    }

    void UIJoystick::_onTouchEnd(FNodeTouchEvent &event)
    {
        _reset(true);
    }

    void UIJoystick::_reset(bool notify)
    {
        const bool changed = _isDragging || _magnitude > 0.0f;
        _isDragging = false;
        _offsetX = 0.0f;
        _offsetY = 0.0f;
        _magnitude = 0.0f;

        // 底盘回到绑定时的位置，不能把上一次触摸位置当成新的默认位置。
        if (_baseNode && _hasBaseInitialPosition)
        {
            _baseNode->setPosition(_baseInitialX, _baseInitialY, _baseInitialZ);
        }
        // 松开或隐藏时，摇杆头回中。
        if (_knobNode)
        {
            const Vec3 &pos = _knobNode->getPosition();
            _knobNode->setPosition(0.0f, 0.0f, pos.getZ());
        }

        // 松开时触发回调(方向归零)
        if (notify && changed && _onChanged)
        {
            _onChanged(0.0f, 0.0f);
        }
    }

    void UIJoystick::_update(float localX, float localY)
    {
        if (_maxDistance <= 0.0f)
        {
            return;
        }

        // 触摸点相对底盘中心的偏移(未设置底盘时以绑定节点中心为原点)
        float dx = localX;
        float dy = localY;
        if (_baseNode)
        {
            const Vec3 &basePos = _baseNode->getPosition();
            dx = localX - basePos.getX();
            dy = localY - basePos.getY();
        }

        // 钳制偏移在半径内
        float len = std::sqrt(dx * dx + dy * dy);
        if (len > _maxDistance)
        {
            dx = dx / len * _maxDistance;
            dy = dy / len * _maxDistance;
            len = _maxDistance;
        }

        // 归一化方向(-1~1)与幅值(0~1)
        _offsetX = dx / _maxDistance;
        _offsetY = dy / _maxDistance;
        _magnitude = len / _maxDistance;

        // 移动摇杆头
        if (_knobNode)
        {
            const Vec3 &pos = _knobNode->getPosition();
            _knobNode->setPosition(dx, dy, pos.getZ());
        }

        // 移动时触发回调
        if (_onChanged)
        {
            _onChanged(_offsetX, _offsetY);
        }
    }

    Node2D *UIJoystick::_findDescendant(Node *node, const std::string &name)
    {
        if (!node)
        {
            return nullptr;
        }
        // 先查直接子节点
        Node2D *found = dynamic_cast<Node2D *>(node->getChildByName(name));
        if (found)
        {
            return found;
        }
        // 递归查子孙节点
        const std::vector<Node *> &children = node->getChildren();
        for (Node *child : children)
        {
            found = _findDescendant(child, name);
            if (found)
            {
                return found;
            }
        }
        return nullptr;
    }
}
