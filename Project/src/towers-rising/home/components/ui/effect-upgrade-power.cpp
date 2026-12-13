#include "../../../core/sprite-resource.h"
#include "effect-upgrade-power.h"
#include "boo.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/asset/bmfont-asset.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kOpenDuration=0.16f, kRollDuration=0.5f, kHoldDuration=0.8f;
constexpr float kMinBarWidth=348, kBarHeight=64, kPadSide=76, kTextGap=14;
// ink的实际墨迹约为原生字号的一半，对应约32px和20px。
constexpr int kValueFontSize=64, kDeltaFontSize=40;
constexpr float kInkBottom=-16;
constexpr auto kFont="fonts/ink.fnt";
constexpr auto kBackground="images/home/effect-upgrade-power-bg.png";
float linearColor(int channel) {
    const float v=channel/255.0f;
    return v<=0.04045f ? v/12.92f : std::pow((v+0.055f)/1.055f,2.4f);
}
}

EffectUpgradePower::EffectUpgradePower(std::string name,Boo::Node* node,std::string uuid)
    : Boo::Component(name,node,uuid), _m_ndBar(nullptr), _m_ndValue(nullptr), _m_ndDelta(nullptr),
      _m_valueText(nullptr), _m_deltaText(nullptr), _m_bmFont(nullptr),
      _m_before(0), _m_after(0), _m_phase(EPhase::None), _m_elapsed(0) {}
EffectUpgradePower::~EffectUpgradePower() {}
void EffectUpgradePower::OnAwake() { _createNodes(); if(getNode()) getNode()->setActive(false); }
void EffectUpgradePower::OnEnable() {}
void EffectUpgradePower::LateUpdate(float) {}
void EffectUpgradePower::OnDisable() {}
void EffectUpgradePower::OnDestroy() {}

void EffectUpgradePower::Update(float deltaTime) {
    if(_m_phase==EPhase::None) return;
    _m_elapsed+=deltaTime;
    switch(_m_phase) {
    case EPhase::Scale: {
        // 与建筑遇袭提示一致：背景由左向右展开，数字原尺寸渐显。
        const float open=std::min(1.0f,_m_elapsed/kOpenDuration);
        if(_m_ndBar) _m_ndBar->setScale(open,1,1);
        if(_m_valueText) _m_valueText->setAlpha(open);
        if(_m_deltaText) _m_deltaText->setAlpha(open);
        if(open>=1) _enterPhase((int)EPhase::Roll);
        break;
    }
    case EPhase::Roll: {
        const float t=std::min(1.0f,_m_elapsed/kRollDuration);
        const int value=t>=1 ? _m_after : int(double(_m_before)+(double(_m_after)-_m_before)*t);
        _layoutValues(value);
        if(t>=1) _enterPhase((int)EPhase::Hold);
        break;
    }
    case EPhase::Hold:
        if(_m_elapsed>=kHoldDuration) {
            _enterPhase((int)EPhase::None);
            if(getNode()) getNode()->setActive(false);
        }
        break;
    default: break;
    }
}

void EffectUpgradePower::show(int before,int after) {
    _m_before=before; _m_after=after;
    const auto change=static_cast<long long>(after)-before;
    _m_delta=(change>=0 ? "+" : "")+std::to_string(change);
    const float valueW=std::max(_measureTextWidth(std::to_string(before),kValueFontSize),
                               _measureTextWidth(std::to_string(after),kValueFontSize));
    const float barW=std::max(kMinBarWidth,2*kPadSide+valueW+kTextGap+_measureTextWidth(_m_delta,kDeltaFontSize));
    if(_m_ndBar) {
        _m_ndBar->setPosition(-barW*0.5f,0,0);
        _m_ndBar->setSize(barW,kBarHeight);
        _m_ndBar->setScale(0,1,1);
    }
    _layoutValues(before);
    if(_m_valueText) _m_valueText->setAlpha(0);
    if(_m_deltaText) _m_deltaText->setAlpha(0);
    if(auto* node=dynamic_cast<Boo::Node2D*>(getNode())) {node->setScale(1,1,1);node->setActive(true);}
    _enterPhase((int)EPhase::Scale);
}

void EffectUpgradePower::_layoutValues(int value) {
    const auto str=std::to_string(value);
    const float valueW=_measureTextWidth(str,kValueFontSize);
    const float deltaW=_measureTextWidth(_m_delta,kDeltaFontSize);
    const float start=-(valueW+kTextGap+deltaW)*0.5f;
    if(_m_valueText) _m_valueText->setText(str);
    if(_m_deltaText) _m_deltaText->setText(_m_delta);
    if(_m_ndValue) _m_ndValue->setPosition(start+valueW*0.5f,_bottomAlignedY(str,kValueFontSize),0);
    if(_m_ndDelta) _m_ndDelta->setPosition(start+valueW+kTextGap+deltaW*0.5f,_bottomAlignedY(_m_delta,kDeltaFontSize),0);
}

float EffectUpgradePower::_bottomAlignedY(const std::string& text,int fontSize) {
    if(!_loadBMFont()) return (fontSize-kValueFontSize)*0.5f;
    int bottom=0;
    for(char ch:text) {const auto g=_m_bmFont->getGlyphData((wchar_t)ch);bottom=std::max(bottom,g.yoffset+g.height);}
    // 引擎单行顶部在nodeY+lineHeight/2，补偿字形偏移，按实际墨迹底边对齐。
    return kInkBottom-fontSize*0.5f+bottom*(float(fontSize)/_m_bmFont->getFontSize());
}
void EffectUpgradePower::_enterPhase(int phase) {_m_phase=(EPhase)phase;_m_elapsed=0;}
bool EffectUpgradePower::_loadBMFont() {
    if(!_m_bmFont) _m_bmFont=dynamic_cast<Boo::BMFontAsset*>(Boo::assetManager->getAsset(kFont,true));
    return _m_bmFont && _m_bmFont->getFontSize()>0;
}
float EffectUpgradePower::_measureTextWidth(const std::string& text,int fontSize) {
    if(!_loadBMFont()) return float(text.size())*fontSize*0.35f;
    float width=0;for(char ch:text) width+=_m_bmFont->getCharWidth((wchar_t)ch);
    return width*fontSize/_m_bmFont->getFontSize();
}

void EffectUpgradePower::_createNodes() {
    auto* node=dynamic_cast<Boo::Node2D*>(getNode());if(!node) return;
    _m_ndBar=new Boo::Node2D("Bar");
    _m_ndBar->setAnchor(0,0.5f);
    _m_ndBar->setPosition(-kMinBarWidth*0.5f,0,0);
    _m_ndBar->setSize(kMinBarWidth,kBarHeight);
    node->addChild(_m_ndBar);
    auto* bar=dynamic_cast<Boo::UISprite*>(_m_ndBar->addComponent("UISprite"));
    if(bar) {bar->setSizeMode(Boo::ESizeMode::Custom);SpriteResource::apply(bar,kBackground);}
    // 数字与背景同级，展开背景时不拉伸或压扁数字。
    auto createText=[node](const char* name,Boo::Node2D*& child,Boo::UIBMFontText*& text,int size,bool delta) {
        child=new Boo::Node2D(name);child->setAnchor(0.5f,0.5f);child->setSize(1,float(size));node->addChild(child);
        text=dynamic_cast<Boo::UIBMFontText*>(child->addComponent("UIBMFontText"));
        if(text) {
            text->setBMFont(kFont);text->setSize(size);text->setLineHeight(size);
            // 米白#F6E4BF、淡金#EBCF88转换到UI着色器需要的线性RGB。
            text->setColor(linearColor(delta?235:246),linearColor(delta?207:228),linearColor(delta?136:191),1);
            text->setText(delta?"+0":"0");
        }
    };
    createText("Value",_m_ndValue,_m_valueText,kValueFontSize,false);
    createText("Delta",_m_ndDelta,_m_deltaText,kDeltaFontSize,true);
}
