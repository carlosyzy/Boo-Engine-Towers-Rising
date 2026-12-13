#include "../../../global/text-colors.h"
#include "popup-element-upgrade.h"
#include "../../../core/sprite-resource.h"
#include "../../../global/global-config.h"
#include "../../../global/global-data.h"
#include "../../home-entity.h"
#include "../home-ui.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/font/bmfont-manager.h"
#include "core/components/ui/ui-button.h"
#include "core/components/ui/ui-input-event-intercept.h"
#include <algorithm>
#include <array>
#include <string>

// C方案：参考图中央卷轴的857x1155区域，按664宽等比落到设计坐标。
static constexpr float kPanelWidth = 664.0f;
static constexpr float kPanelHeight = 896.0f;
static constexpr float kColumnX = 140.0f;
static constexpr float kLevelY = 272.0f;
static constexpr float kLevelBannerHeight = 48.0f;
static constexpr float kBuildingY = 158.0f;
static constexpr float kBuildingHeight = 164.0f;
static constexpr float kCostY = -270.0f;
static constexpr int kCostFontSize = 48;

namespace {
Boo::Node2D* makeNode(Boo::Node* parent,const std::string& name,float x,float y,float w,float h) {
    auto* n=new Boo::Node2D(name);parent->addChild(n);
    n->setAnchor(0.5f,0.5f);n->setPosition(x,y,0);n->setSize(w,h);return n;
}
Boo::Node2D* makeSprite(Boo::Node* parent,const std::string& name,const std::string& resource,
                        float x,float y,float w,float h) {
    auto* n=makeNode(parent,name,x,y,w,h);
    auto* sp=dynamic_cast<Boo::UISprite*>(n->addComponent("UISprite"));
    sp->setSizeMode(Boo::ESizeMode::Custom);SpriteResource::apply(sp,resource,false);return n;
}
Boo::Node2D* makeText(Boo::Node* parent,const std::string& name,const std::string& value,
                     float x,float y,int size,const char* color=TextColors::Normal) {
    auto* n=makeNode(parent,name,x,y,0,0);
    auto* t=dynamic_cast<Boo::UIBMFontText*>(n->addComponent("UIBMFontText"));
    t->setBMFont("fonts/ink.fnt");t->setSize(size);t->setLineHeight(size);t->setColor(color);t->setText(value);return n;
}
void setText(Boo::Node2D* n,const std::string& value) {
    if(auto* t=dynamic_cast<Boo::UIBMFontText*>(n?n->getComponent("UIBMFontText"):nullptr)) t->setText(value);
}
// 每一行作为整体居中；下一级仅将实际数值染为朱砂红。
void layoutProduction(Boo::Node2D* row,const std::array<std::string,3>& parts,bool next) {
    std::array<float,3> widths{};
    float total=0;
    for(int i=0;i<3;++i) {
        auto* n=dynamic_cast<Boo::Node2D*>(row->getChildByName("Part"+std::to_string(i)));
        auto* t=dynamic_cast<Boo::UIBMFontText*>(n->getComponent("UIBMFontText"));
        t->setText(parts[i]);t->setColor(next&&i==1?TextColors::Positive:TextColors::Normal);
        float h=0;
        Boo::BMFontManager::getInstance()->getTextSize(t->getText(),t->getSize(),t->getLineHeight(),t->getBMFont(),widths[i],h);
        total+=widths[i];
    }
    const float scale=std::min(1.0f,216.0f/std::max(total,1.0f));
    row->setScale(scale,scale,1);
    float left=-total*0.5f;
    for(int i=0;i<3;++i) {
        auto* n=dynamic_cast<Boo::Node2D*>(row->getChildByName("Part"+std::to_string(i)));
        n->setPosition(left+widths[i]*0.5f,0,0);left+=widths[i];
    }
}
}

PopupElementUpgrade::PopupElementUpgrade(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_elementName("")
	, _m_cost(0)
	, _m_ndMask(nullptr)
	, _m_ndPanel(nullptr)
	, _m_ndBg(nullptr)
	, _m_ndContent(nullptr)
	, _m_ndTitleBar(nullptr)
	, _m_ndTitle(nullptr)
	, _m_ndBtnUpgrade(nullptr)
	, _m_ndUpgrade(nullptr)
	, _m_ndUpgradeText(nullptr)
	, _m_ndCoin(nullptr)
	, _m_ndCur(nullptr)
	, _m_ndNext(nullptr)
	, _m_ndCurLevel(nullptr)
	, _m_ndNextLevel(nullptr)
	, _m_ndBtnClose(nullptr)
	, _m_isAnimating(false)
	, _m_isHiding(false)
	, _m_animTime(0.0f)
	, _m_animDuration(0.15f)
	, _m_animFromScale(0.5f)
	, _m_animToScale(1.0f)
{
}

PopupElementUpgrade::~PopupElementUpgrade() {}


void PopupElementUpgrade::OnAwake() {_createMask();_createPanel();}
void PopupElementUpgrade::OnEnable() {}
void PopupElementUpgrade::Update(float dt) {_layoutBuildings();_updatePanelAnim(dt);}
void PopupElementUpgrade::LateUpdate(float) {}
void PopupElementUpgrade::OnDisable() {}
void PopupElementUpgrade::OnDestroy() {}

void PopupElementUpgrade::_layoutBuildings() {
    const auto layout=[](Boo::Node2D* n,const std::string& resource,float x) {
        if(!n) return;
        const auto size=SpriteResource::originalSize(resource);
        if(size.first<=0||size.second<=0) return;
        // 现有建筑原图带透明留白，按同一画布比例适配卡片的建筑区。
        const float width=284.0f;
        const float height=width*size.second/size.first;
        const float fit=std::min(1.0f,kBuildingHeight/height);
        n->setSize(width*fit,height*fit);n->setScale(1,1,1);
        n->setPosition(x,kBuildingY,0);
    };
    layout(_m_ndCur,_m_curResource,-kColumnX);layout(_m_ndNext,_m_nextResource,kColumnX);
}

void PopupElementUpgrade::show(const std::string& title,const std::string& name,int level,int cost) {
    _m_elementName=name;_m_cost=cost;
    const std::string image=name=="Home"?"Main":name;
    _m_curResource="images/element/"+image+std::to_string(level)+".png";
    _m_nextResource="images/element/"+image+std::to_string(level+1)+".png";
    setText(_m_ndTitle,title);
    setText(_m_ndCurLevel,"当前 Lv."+std::to_string(level+1));
    setText(_m_ndNextLevel,"升级后 Lv."+std::to_string(level+2));
    SpriteResource::apply(dynamic_cast<Boo::UISprite*>(_m_ndCur->getComponent("UISprite")),_m_curResource,false);
    SpriteResource::apply(dynamic_cast<Boo::UISprite*>(_m_ndNext->getComponent("UISprite")),_m_nextResource,false);
    _layoutBuildings();
    int exp=0,power=0;
    if(name=="Home") {
        if(const auto* c=GlobalConfig::getHomeConfig(level)){exp=c->rewardExp;power=c->rewardPower;}
    } else if(const auto* c=GlobalConfig::getHomeElementConfig(name,level)){exp=c->rewardExp;power=c->rewardPower;}
    for(int i=0;i<2;++i) {
        auto* reward=_m_ndContent->getChildByName("UpgradeReward"+std::to_string(i));
        setText(dynamic_cast<Boo::Node2D*>(reward->getChildByName("Text")),
                std::string(i==0?"经验×":"战力×")+std::to_string(i==0?exp:power));
        int cd=0,cap=0;
        const bool produces=GlobalConfig::getBuildingOutputConfig(name,level+i,cd,cap)&&cd>0&&cap>0;
        auto* column=dynamic_cast<Boo::Node2D*>(_m_ndContent->getChildByName(i==0?"CurrentProduction":"NextProduction"));
        auto* interval=dynamic_cast<Boo::Node2D*>(column->getChildByName("Interval"));
        auto* capacity=dynamic_cast<Boo::Node2D*>(column->getChildByName("Capacity"));
        layoutProduction(interval,produces?std::array<std::string,3>{"每",std::to_string(cd),"秒1枚金币"}:
                         std::array<std::string,3>{"无金币产出","",""},i==1);
        layoutProduction(capacity,produces?std::array<std::string,3>{"存储上限",std::to_string(cap),"枚"}:
                         std::array<std::string,3>{"存储上限","0","枚"},i==1);
    }
    setText(_m_ndUpgradeText,"-"+std::to_string(cost));
    auto* t=dynamic_cast<Boo::UIBMFontText*>(_m_ndUpgradeText->getComponent("UIBMFontText"));
    float w=0,h=0;
    Boo::BMFontManager::getInstance()->getTextSize(t->getText(),kCostFontSize,kCostFontSize,t->getBMFont(),w,h);
    const float left=-(54.0f+10.0f+w)*0.5f;
    _m_ndCoin->setPosition(left+27.0f,kCostY,0);
    _m_ndUpgradeText->setPosition(left+64.0f+w*0.5f,kCostY,0);
    if(_node)_node->setActive(true);
    _m_isHiding=false;_m_isAnimating=true;_m_animTime=0;
    _m_animFromScale=_m_ndPanel?_m_ndPanel->getScale().getX():0.5f;_m_animToScale=1;
}
void PopupElementUpgrade::hide() {
    if(_m_isHiding)return;
    _m_isHiding=true;_m_isAnimating=true;_m_animTime=0;
    if(_m_ndPanel)_m_animFromScale=_m_ndPanel->getScale().getX();
    _m_animToScale=0.5f;
}

void PopupElementUpgrade::_createMask()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	_m_ndMask = new Boo::Node2D("Mask");
	node->addChild(_m_ndMask);
	_m_ndMask->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndMask->setSize(720.0f, 1600.0f);
	_m_ndMask->setAnchor(0.5f, 0.5f);

	// 默认图，黑色半透明
	Boo::UISprite* maskSprite = dynamic_cast<Boo::UISprite*>(_m_ndMask->addComponent("UISprite"));
	if (maskSprite) {
		// maskSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(maskSprite, Boo::AssetBuiltinTexture::Default);
		maskSprite->setColor(0.0f, 0.0f, 0.0f, 0.85f);
	}

	// 点击遮罩关闭(拦截参数true，阻止穿透)
	_m_ndMask->addComponent("UIButton");
	Boo::UIButton* maskBtn = dynamic_cast<Boo::UIButton*>(_m_ndMask->getComponent("UIButton"));
	maskBtn->setType(Boo::EUIButtonType::Scale);
	if (maskBtn) {
		maskBtn->setPressedScale(1.0f, 1.0f, 1.0f); // 全屏遮罩不做按压缩放
		maskBtn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			Boo::audioManager->playSound("audios/button.mp3");
			hide();
		});
	}
}


void PopupElementUpgrade::_createPanel() {
    if(!getNode())return;
    _m_ndPanel=makeNode(getNode(),"panel",0,-36.5f,kPanelWidth,kPanelHeight);
    _m_ndPanel->setScale(0.5f,0.5f,0.5f);_m_ndPanel->addComponent("UIInputEventIntercept");
    // 保留原有节点分层：卷轴只提供空白底板，所有卡片和装饰分别绘制。
    _m_ndBg=makeSprite(_m_ndPanel,"Background","images/home/popup-panel-0.png",0,0,kPanelWidth,kPanelHeight);
    _m_ndTitleBar=makeNode(_m_ndPanel,"TitleBar",0,0,kPanelWidth,kPanelHeight);
    makeSprite(_m_ndTitleBar,"TitleFlourishLeft","images/home/home-atlas.atlas#upgrade-cloud-flourish.png",-124,345,92,24);
    auto* titleRight=makeSprite(_m_ndTitleBar,"TitleFlourishRight","images/home/home-atlas.atlas#upgrade-cloud-flourish.png",124,345,92,24);
    titleRight->setScale(-1,1,1);
    _m_ndTitle=makeText(_m_ndTitleBar,"Title","升级",0,345,96);
    _m_ndContent=makeNode(_m_ndPanel,"Content",0,0,kPanelWidth,kPanelHeight);
    for(int i=0;i<2;++i) {
        const float x=i==0?-kColumnX:kColumnX;
        const std::string prefix=i==0?"Current":"Next";
        makeSprite(_m_ndContent,prefix+"CardFrame","images/home/home-atlas.atlas#upgrade-card-frame.png",x,130,234,296);
        auto* levelBanner=makeSprite(_m_ndContent,prefix+"LevelBackground",
                                    "images/home/home-atlas.atlas#building-detail-banner.png",
                                    x,kLevelY,152,kLevelBannerHeight);
        auto* level=makeText(levelBanner,i==0?"CurLevel":"NextLevel","",0,0,32,TextColors::White);
        if(i==0) _m_ndCurLevel=level;
        else _m_ndNextLevel=level;
        auto* divider=makeNode(_m_ndContent,prefix+"ProductionDivider",x,72,216,8);
        for(int side=0;side<2;++side) {
            auto* line=makeSprite(divider,side==0?"LeftLine":"RightLine",Boo::AssetBuiltinTexture::Default,side==0?-58.0f:58.0f,0,100,1);
            dynamic_cast<Boo::UISprite*>(line->getComponent("UISprite"))->setColor(0.60f,0.45f,0.27f,0.8f);
        }
        auto* diamond=makeSprite(divider,"Diamond",Boo::AssetBuiltinTexture::Default,0,0,7,7);
        diamond->setEulerAngles(0,0,45);
        dynamic_cast<Boo::UISprite*>(diamond->getComponent("UISprite"))->setColor(0.60f,0.45f,0.27f,1);
        auto* inset=makeSprite(diamond,"Inset",Boo::AssetBuiltinTexture::Default,0,0,4,4);
        dynamic_cast<Boo::UISprite*>(inset->getComponent("UISprite"))->setColor(0.95f,0.89f,0.76f,1);
    }
    makeSprite(_m_ndContent,"RewardBackground","images/home/upgrade-reward-frame.png",0,-143,520,174);
    makeSprite(_m_ndContent,"RewardFlourishLeft","images/home/home-atlas.atlas#upgrade-cloud-flourish.png",-132,-65,92,24);
    auto* rewardRight=makeSprite(_m_ndContent,"RewardFlourishRight","images/home/home-atlas.atlas#upgrade-cloud-flourish.png",132,-65,92,24);
    rewardRight->setScale(-1,1,1);
    _m_ndCur=makeSprite(_m_ndContent,"Cur","",-kColumnX,kBuildingY,284,kBuildingHeight);
    _m_ndNext=makeSprite(_m_ndContent,"Next","",kColumnX,kBuildingY,284,kBuildingHeight);
    _m_ndUpgrade=makeSprite(_m_ndContent,"Upgrade","images/home/home-atlas.atlas#Upgrade.png",0,150,38,57);
    _m_ndUpgrade->setEulerAngles(0,0,-90);
    for(int i=0;i<2;++i) {
        auto* column=makeNode(_m_ndContent,i==0?"CurrentProduction":"NextProduction",i==0?-kColumnX:kColumnX,0,234,90);
        for(int row=0;row<2;++row) {
            auto* line=makeNode(column,row==0?"Interval":"Capacity",0,row==0?43.0f:10.0f,216,36);
            for(int part=0;part<3;++part)makeText(line,"Part"+std::to_string(part),"",0,0,36);
        }
    }
    makeText(_m_ndContent,"RewardTitle","升级奖励",0,-65,44);
    for(int i=0;i<2;++i) {
        auto* item=makeNode(_m_ndContent,"UpgradeReward"+std::to_string(i),i==0?-100.0f:100.0f,-140,120,120);
        makeSprite(item,"Icon",i==0?"images/icons/icons-atlas.atlas#icon-exp.png":"images/icons/icons-atlas.atlas#icon-power.png",0,0,102,102);
        makeText(item,"Text","",0,-56,36);
    }
    _m_ndCoin=makeSprite(_m_ndContent,"Coin","images/icons/icons-atlas.atlas#icon-gold.png",-40,kCostY,54,54);
    _m_ndUpgradeText=makeText(_m_ndContent,"UpgradeText","",30,kCostY,kCostFontSize);
    // 按钮使用独立UISprite；按压时底图和文字一起缩放。
    _m_ndBtnUpgrade=makeSprite(_m_ndContent,"BtnUpgrade","images/home/home-atlas.atlas#BtnClick.png",0,-337,265.6f,65.6f);
    makeText(_m_ndBtnUpgrade,"UpgradeLabel","升级",0,0,67.2f,TextColors::White);
    auto* button=dynamic_cast<Boo::UIButton*>(_m_ndBtnUpgrade->addComponent("UIButton"));
    button->setType(Boo::EUIButtonType::Scale);
    button->setOnClickListener([this](Boo::FNodeTouchEvent&) {
        Boo::audioManager->playSound("audios/button.mp3");
        if(!GlobalData::canUpgradeElement(_m_elementName)||GlobalData::getPlayerGold()<_m_cost)return;
        const int from=GlobalData::getElementLevel(_m_elementName);
        if(HomeEntity::homeUI)HomeEntity::homeUI->onElementUpgraded(_m_elementName,from,from+1,_m_cost);
        hide();
    });
    _m_ndBtnClose=makeSprite(_m_ndPanel,"BtnClose","images/home/home-atlas.atlas#BtnClose.png",284,401,54,54);
    auto* close=dynamic_cast<Boo::UIButton*>(_m_ndBtnClose->addComponent("UIButton"));
    close->setType(Boo::EUIButtonType::Scale);
    close->setOnClickListener([this](Boo::FNodeTouchEvent&){Boo::audioManager->playSound("audios/button.mp3");hide();});
}

void PopupElementUpgrade::_updatePanelAnim(float deltaTime)
{
	if (!_m_isAnimating || !_m_ndPanel) return;

	_m_animTime += deltaTime;
	_m_animDuration = _m_isHiding ? 0.15f : 0.40f;
	float t = _m_animTime / _m_animDuration;
	if (t < 0.0f) t = 0.0f;
	if (t >= 1.0f) {
		t = 1.0f;
		_m_isAnimating = false;
	}

	const auto smoothStep = [](float value) {
		return value * value * (3.0f - 2.0f * value);
	};
	float scale;
	if (_m_isHiding) {
		scale = _m_animFromScale + (_m_animToScale - _m_animFromScale) * smoothStep(t);
	} else if (t < 0.48f) {
		// 先放大到最终大小的106%。
		scale = _m_animFromScale + (_m_animToScale * 1.06f - _m_animFromScale) * smoothStep(t / 0.48f);
	} else if (t < 0.76f) {
		// 轻微回缩到98%。
		scale = _m_animToScale * (1.06f - 0.08f * smoothStep((t - 0.48f) / 0.28f));
	} else {
		// 回到最终大小。
		scale = _m_animToScale * (0.98f + 0.02f * smoothStep((t - 0.76f) / 0.24f));
	}
	_m_ndPanel->setScale(scale, scale, scale);

	// 关闭动画结束，隐藏节点(不销毁，下次show直接复用)
	if (t >= 1.0f && _m_isHiding) {
		_m_isHiding = false;
		if (_node) {
			_node->setActive(false);
		}
	}
}
