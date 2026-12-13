#pragma once
#include "../../../core/sprite-resource.h"
#include "core/scene/node-2d.h"

// 固定节点宽度，高度按原图宽高比计算；不使用节点缩放适配。
inline void layoutBuildingIcon(Boo::Node2D* node, float x, const std::string& resource, float width = 254.4f)
{
    if (!node) return;
    const auto source = SpriteResource::originalSize(resource);
    if (source.first <= 0 || source.second <= 0) return;
    const float height = width * static_cast<float>(source.second) / source.first;
    node->setSize(width, height);
    node->setScale(1.0f, 1.0f, 1.0f);
    node->setPosition(x, 140.0f + height * 0.05406f, 0.0f);
}
