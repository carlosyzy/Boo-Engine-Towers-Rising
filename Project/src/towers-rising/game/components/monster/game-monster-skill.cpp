#include "game-monster-skill.h"
#include "../game-mgr.h"
#include "../../../core/sprite-resource.h"
#include "../../../global/global-config.h"
#include "boo.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "../../game-entity.h"
#include "../player/game-player.h"
#include "../build/game-build.h"
#include <algorithm>
#include <cmath>
GameMonsterSkill::GameMonsterSkill(std::string name, Boo::Node* node, std::string uuid)
    : Boo::Component(name,node,uuid) { _layer=Boo::EComponentLayer::Layer2D; }
void GameMonsterSkill::OnAwake() {
    auto* node=dynamic_cast<Boo::Node2D*>(getNode());
    if (!node) return;
    node->setSize(20,20);
    auto* sprite=dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"));
    if (sprite) { sprite->setSizeMode(Boo::ESizeMode::Custom);  }
}
void GameMonsterSkill::init(float dx,float dy,int damage,float distance,bool player,int monsterId) {
    float length=std::sqrt(dx*dx+dy*dy);
    if(length>0.0001f) { _dx=dx/length; _dy=dy/length; }
    auto* node=dynamic_cast<Boo::Node2D*>(getNode());
    if(node) {
        const auto* config=GlobalConfig::getMonsterConfig(monsterId);
        if(!config || config->skillRes.empty()) {node->destroy();return;}
        const std::string& resource=config->skillRes;
        auto* sprite=dynamic_cast<Boo::UISprite*>(node->getComponent("UISprite"));
        const auto size=SpriteResource::originalSize(resource);
        const float width=monsterId==2009?34.0f:(monsterId==2003?46.0f:(monsterId==2013?54.0f:66.0f));
        if(config->type==2) node->setSize(width * (25.0f / 40.0f),25.0f);
        else if(size.first>0) node->setSize(width,width*size.second/size.first);
        else node->setSize(width,monsterId==2013?28.0f:22.0f);
        SpriteResource::apply(sprite,resource,true);
        _rotation=std::atan2(_dy,_dx)*57.2957795f;
        // 远程怪物的技能自转；飞行怪物的弹体只保持发射朝向。
        _spin=config->type==1;
        node->setEulerAngles(0,0,_rotation);
    }
    _damage=damage; _distance=std::max(0.0f,distance); _player=player; _ready=true;
}
void GameMonsterSkill::Update(float dt) {
    if (!GameMgr::applyBattleTime(dt)) return;
    if (GameEntity::gameState == EGameState::WaveClear || GameEntity::gameState == EGameState::Result ||
        (GameEntity::gameBuild && !GameEntity::gameBuild->isAlive())) {
        if (getNode()) getNode()->destroy();
        _ready = false;
        return;
    }
    if(!GameEntity::canSimulateCombat()) return;
    auto* node=dynamic_cast<Boo::Node2D*>(getNode());
    if (!_ready || !node) return;
    if(_spin) { _rotation+=720.0f*dt; node->setEulerAngles(0,0,_rotation); }
    float step=std::min(std::max(0.0f,dt)*400.0f,_distance-_travel);
    auto pos=node->getPosition();
    GameActor* target=_player ? static_cast<GameActor*>(GameEntity::gamePlayer) : static_cast<GameActor*>(GameEntity::gameBuild);
    if(target && target->isAlive() && target->getNode2D()) {
        auto p=target->getNode2D()->getPosition();
        float x=p.getX()-pos.getX(), y=p.getY()-pos.getY();
        float t=std::max(0.0f,std::min(step,x*_dx+y*_dy));
        x-=t*_dx; y-=t*_dy;
        if(x*x+y*y<=25.0f*25.0f) { target->beAttack(_damage,nullptr,false); _ready=false; node->destroy(); return; }
    }
    _travel+=step;
    float y=pos.getY()+_dy*step;
    node->setPosition(pos.getX()+_dx*step,y,y*0.001f);
    if(_travel>=_distance) { _ready=false; node->destroy(); }
}
