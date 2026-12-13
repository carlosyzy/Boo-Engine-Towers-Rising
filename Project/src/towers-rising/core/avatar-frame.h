#pragma once
#include "sprite-resource.h"
#include "core/scene/node-2d.h"

// Measured connected inner alpha opening of each original 250x250 frame.
// Fit its opening to 83x83, overlapping the fixed 85x85 avatar by 2px.
namespace AvatarFrame {
inline void apply(Boo::UISprite* sprite,const std::string& reference,bool async=false) {
    if(!sprite) return;
    struct Opening {const char* frame;float left,top,right,bottom;};
    static const Opening openings[] = {
        {"frame-100.png",35,38,214,217},
        {"frame-101.png",46,48,204,202},
        {"frame-102.png",34,35,215,209},
        {"frame-103.png",35,38,214,216},
        {"frame-104.png",41,43,208,208},
        {"frame-105.png",41,42,209,208},
        {"frame-106.png",33,45,217,227},
        {"frame-107.png",38,41,212,217},
        {"frame-108.png",40,46,210,212},
        {"frame-109.png",41,51,209,212},
        {"frame-110.png",36,38,214,219},
        {"frame-111.png",38,43,212,213},
        {"frame-112.png",45,52,205,213},
        {"frame-113.png",45,46,204,209},
        {"frame-114.png",36,45,214,217},
        {"frame-115.png",45,48,203,204},
    };
    auto* node=dynamic_cast<Boo::Node2D*>(sprite->getNode());
    if(node && node->getParent()) {
        auto* avatar=dynamic_cast<Boo::Node2D*>(node->getParent()->getChildByName("avatar"));
        if(!avatar) avatar=dynamic_cast<Boo::Node2D*>(node->getParent()->getChildByName("Avatar"));
        if(avatar) for(const auto& o:openings) if(SpriteResource::frameName(reference)==o.frame) {
            const float sx=(avatar->getSize().getWidth()-2.0f)/(o.right-o.left);
            const float sy=(avatar->getSize().getHeight()-2.0f)/(o.bottom-o.top);
            const auto center=avatar->getPosition();
            node->setSize(250.0f*sx,250.0f*sy);
            node->setPosition(center.getX()-(0.5f*(o.left+o.right)-125.0f)*sx,
                center.getY()+(0.5f*(o.top+o.bottom)-125.0f)*sy,center.getZ());
            break;
        }
    }
    sprite->setSizeMode(Boo::ESizeMode::Custom);
    SpriteResource::apply(sprite,reference,async);
}
}
