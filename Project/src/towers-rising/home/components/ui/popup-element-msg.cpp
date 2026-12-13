#include "../../../global/text-colors.h"
#include "building-icon-layout.h"
#include "../../../core/sprite-resource.h"
#include "popup-element-msg.h"
#include "boo.h"
#include "log.h"
#include "../../../global/global-data.h"
#include "../../../global/global-config.h"
#include <algorithm>
#include "../../home-entity.h"
#include "../home-ui.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include "core/components/ui/ui-input-event-intercept.h"

// panel尺寸保持原设计，底板统一使用popup-panel-0.png并由bg节点适配。
static const float kPanelWidth = 657.0f;
static const float kPanelHeight = 815.0f;
PopupElementMsg::PopupElementMsg(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_elementName("")
	, _m_desc("")
	, _m_ndMask(nullptr)
	, _m_ndPanel(nullptr)
	, _m_ndBg(nullptr)
	, _m_ndContent(nullptr)
	, _m_ndTitleBar(nullptr)
	, _m_ndTitle(nullptr)
	, _m_ndExit(nullptr)
	, _m_ndLevel(nullptr)
	, _m_ndIcon(nullptr)
	, _m_ndMsg(nullptr)
	, _m_isAnimating(false)
	, _m_isHiding(false)
	, _m_animTime(0.0f)
	, _m_animDuration(0.15f)
	, _m_animFromScale(0.5f)
	, _m_animToScale(1.0f)
{
}

PopupElementMsg::~PopupElementMsg() {}

void PopupElementMsg::OnAwake()
{
	_createMask();
	_createPanel();
	// 不播动画，首次show时弹出
}

void PopupElementMsg::OnEnable() {}

void PopupElementMsg::Update(float deltaTime)
{
	_layoutIcon();
	_updatePanelAnim(deltaTime);
}

void PopupElementMsg::LateUpdate(float deltaTime) {}

void PopupElementMsg::OnDisable() {}

void PopupElementMsg::OnDestroy()
{
}

void PopupElementMsg::setElementName(const std::string& name)
{
	_m_elementName = name;
}

void PopupElementMsg::show(const std::string& title, int level, const std::string& elementImage, const std::string& desc)
{
	_m_elementName = elementImage;
	_m_desc = desc;

	// Title：标题
	Boo::UIBMFontText* titleText = dynamic_cast<Boo::UIBMFontText*>(_m_ndTitle ? _m_ndTitle->getComponent("UIBMFontText") : nullptr);
	if (titleText) {
		titleText->setText(title);
	}

	// Level：等级
	Boo::UIBMFontText* levelText = dynamic_cast<Boo::UIBMFontText*>(_m_ndLevel ? _m_ndLevel->getComponent("UIBMFontText") : nullptr);
	if (levelText) {
		levelText->setText("Lv." + std::to_string(level + 1));
	}

	// msg：描述文本
	Boo::UIBMFontText* msgText = dynamic_cast<Boo::UIBMFontText*>(_m_ndMsg ? _m_ndMsg->getComponent("UIBMFontText") : nullptr);
	if (msgText) {
		// 右侧说明最多十个汉字一行，避免沿用旧弹窗的宽行。
        std::string wrapped; int count=0;
        for(size_t i=0;i<desc.size();) {
         unsigned char c=static_cast<unsigned char>(desc[i]);
         size_t bytes=c<0x80?1:c<0xe0?2:c<0xf0?3:4;
         if(c=='\n'){++i;continue;}
         wrapped.append(desc,i,bytes);i+=bytes;
         ++count;
         if(count>=10 && i<desc.size()) {
          // 句读留在上一行，避免标点单独占一行。
          const std::string next=desc.substr(i,3);
          if(next!="，" && next!="。" && next!="、") {wrapped+='\n';count=0;}
         }
        }
        msgText->setText(wrapped);
        const float w=_m_ndMsg->getSize().getWidth();
        const float fit=w>260.0f?260.0f/w:1.0f;
        _m_ndMsg->setScale(fit,fit,1.0f);
	}

	// icon：元素图片 images/element/{elementImage}{level}.png，固定显示高度并保持原图比例。
	Boo::UISprite* iconSprite = dynamic_cast<Boo::UISprite*>(_m_ndIcon ? _m_ndIcon->getComponent("UISprite") : nullptr);
	if (iconSprite) {
		_m_ndIcon->setScale(1.0f, 1.0f, 1.0f);
		_m_iconResource = "images/element/" + elementImage + std::to_string(level) + ".png";
        SpriteResource::apply(iconSprite, _m_iconResource, false);
	}

	_layoutIcon();
	_refreshRequirements(level);

	// 激活节点(已激活无操作)，mask直接显示
	if (_node) {
		_node->setActive(true);
	}

	// panel弹出动画：当前scale -> 1.0
	_m_isHiding = false;
	_m_isAnimating = true;
	_m_animTime = 0.0f;
	if (_m_ndPanel) {
		_m_animFromScale = _m_ndPanel->getScale().getX();
	}
	_m_animToScale = 1.0f;
}

void PopupElementMsg::hide()
{
	if (_m_isHiding) return;
	_m_isHiding = true;
	_m_isAnimating = true;
	_m_animTime = 0.0f;
	// 从当前scale开始缩小
	if (_m_ndPanel) {
		_m_animFromScale = _m_ndPanel->getScale().getX();
	}
	_m_animToScale = 0.5f;
}

// =========================================================================
// 遮罩创建(统一结构：720x1280默认图+黑色半透明+点击关闭+拦截)
// =========================================================================

void PopupElementMsg::_createMask()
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

// =========================================================================
// 面板创建(底板+标题栏+退出/等级/图片/描述)
// =========================================================================

void PopupElementMsg::_createPanel()
{
	Boo::Node2D* node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!node) return;

	// panel是面板本体：尺寸=底板尺寸(缩放动画以面板中心对称)
	_m_ndPanel = new Boo::Node2D("panel");
	node->addChild(_m_ndPanel);
	_m_ndPanel->setPosition(2.5f, -6.5f, 0.0f);
	_m_ndPanel->setSize(kPanelWidth, kPanelHeight);
	_m_ndPanel->setAnchor(0.5f, 0.5f);
	_m_ndPanel->setScale(0.5f, 0.5f, 0.5f); // 初始0.5，show时弹出

	// 点击面板区域不触发后面的事件
	_m_ndPanel->addComponent("UIInputEventIntercept");

	// bg：panel第一个子节点，背景 PopipPanel0 (657x815)，尺寸与panel一样
	_m_ndBg = new Boo::Node2D("PopipPanel0");
	_m_ndPanel->addChild(_m_ndBg);
	_m_ndBg->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndBg->setSize(kPanelWidth, kPanelHeight);
	_m_ndBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite* bgSprite = dynamic_cast<Boo::UISprite*>(_m_ndBg->addComponent("UISprite"));
	if (bgSprite) {
		// bgSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(bgSprite, "images/home/popup-panel-0.png", true);
	}

	// TitleBar：panel第二个子节点(@(0,0)，子节点直接用panel局部坐标)
	_m_ndTitleBar = new Boo::Node2D("TitleBar");
	_m_ndPanel->addChild(_m_ndTitleBar);
	_m_ndTitleBar->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndTitleBar->setSize(kPanelWidth, kPanelHeight);
	_m_ndTitleBar->setAnchor(0.5f, 0.5f);

	// TitleBar内bg：统一标题细线
	Boo::Node2D* titleBarBg = new Boo::Node2D("bg");
	_m_ndTitleBar->addChild(titleBarBg);
	titleBarBg->setPosition(0.0f, 277.0f, 0.0f);
	titleBarBg->setSize(537.0f, 3.0f);
	titleBarBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite* titleBarSprite = dynamic_cast<Boo::UISprite*>(titleBarBg->addComponent("UISprite"));
	if (titleBarSprite) {
		// titleBarSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(titleBarSprite, "images/home/popup-title-line-0.png", true);
	}

	// Title：标题文字(fs83,#282820，show中设置动态元素名)
	_m_ndTitle = new Boo::Node2D("Title");
	_m_ndTitleBar->addChild(_m_ndTitle);
	_m_ndTitle->setPosition(0.0f, 308.5f, 0.0f);
	_m_ndTitle->setSize(240.0f, 100.0f);
	_m_ndTitle->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* titleText = dynamic_cast<Boo::UIBMFontText*>(_m_ndTitle->addComponent("UIBMFontText"));
	if (titleText) {
		// titleText->setMaterial("shader/ui.mtl");
		titleText->setBMFont("fonts/ink.fnt");
		titleText->setSize(76);
		titleText->setLineHeight(76);
		titleText->setColor(TextColors::Normal);
	}

	// Content：panel第三个子节点，内容区容器(@(0,0)与panel同尺寸，子节点直接用panel局部坐标)
	_m_ndContent = new Boo::Node2D("Content");
	_m_ndPanel->addChild(_m_ndContent);
	_m_ndContent->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndContent->setSize(kPanelWidth, kPanelHeight);
	_m_ndContent->setAnchor(0.5f, 0.5f);

	// Level：等级(fs58,#282820，show中设置文本)
	_m_ndLevel = new Boo::Node2D("Level");
	_m_ndContent->addChild(_m_ndLevel);
	_m_ndLevel->setPosition(170.0f, 235.0f, 0.0f);
	_m_ndLevel->setSize(120.0f, 80.0f);
	_m_ndLevel->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* levelText = dynamic_cast<Boo::UIBMFontText*>(_m_ndLevel->addComponent("UIBMFontText"));
	if (levelText) {
		// levelText->setMaterial("shader/ui.mtl");
		levelText->setBMFont("fonts/ink.fnt");
		levelText->setSize(37);
		levelText->setLineHeight(37);
		levelText->setColor(TextColors::Normal);
	}

	// 建筑预览限制在330x230范围内，等级放在图片右上方。
	_m_ndIcon = new Boo::Node2D("icon");
	_m_ndContent->addChild(_m_ndIcon);
	_m_ndIcon->setPosition(-138.0f, 140.0f, 0.0f);
	_m_ndIcon->setAnchor(0.5f, 0.5f);
	Boo::UISprite* iconSprite = dynamic_cast<Boo::UISprite*>(_m_ndIcon->addComponent("UISprite"));
	if (iconSprite) {
		// iconSprite->setMaterial("shader/ui.mtl");
		// Raw模式：设置贴图后节点尺寸=纹理原始尺寸
		iconSprite->setSizeMode(Boo::ESizeMode::Custom);
	}

	// msg：描述文本(fs40,#282820，show中设置文本)，位于退出按钮上方
	_m_ndMsg = new Boo::Node2D("msg");
	_m_ndContent->addChild(_m_ndMsg);
	_m_ndMsg->setPosition(151.0f, 154.0f, 0.0f);
	_m_ndMsg->setSize(480.0f, 110.0f);
	_m_ndMsg->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* msgText = dynamic_cast<Boo::UIBMFontText*>(_m_ndMsg->addComponent("UIBMFontText"));
	if (msgText) {
		// msgText->setMaterial("shader/ui.mtl");
		msgText->setBMFont("fonts/ink.fnt");
		msgText->setSize(34);
		msgText->setLineHeight(40);
		msgText->setColor(TextColors::Normal);
	}

 // 所有装饰单独成图、单独挂节点；建筑后不再叠加山水背景。
 auto art = [this](const std::string& name,const std::string& file,
                   float x,float y,float w,float h) {
  auto* n=new Boo::Node2D(name);_m_ndContent->addChild(n);
  n->setAnchor(0.5f,0.5f);n->setPosition(x,y,0);n->setSize(w,h);
  auto* sp=dynamic_cast<Boo::UISprite*>(n->addComponent("UISprite"));
  SpriteResource::apply(sp,"images/home/home-atlas.atlas#building-detail-"+file+".png",false);
 };
 art("ConditionsBanner","banner",0,-12,318,48);
 const char* icons[]={"person","coins"};
 for(int i=0;i<2;++i) {
  float y=-90.0f-i*75.0f;
  art("ConditionRow"+std::to_string(i),"row-fit",0,y,548,54);
  art("ConditionIcon"+std::to_string(i),icons[i],-239,y,34,34);
 }
 auto rule = [this](const std::string& name,float x,float y,float w,float h,float alpha) {
  auto* n=new Boo::Node2D(name);_m_ndContent->addChild(n);
  n->setAnchor(0.5f,0.5f);n->setPosition(x,y,0);n->setSize(w,h);
  auto* sp=dynamic_cast<Boo::UISprite*>(n->addComponent("UISprite"));
  SpriteResource::apply(sp,Boo::AssetBuiltinTexture::Default);
  sp->setColor(0.46f,0.36f,0.24f,alpha);
 };
 rule("OverviewDivider",14,140,1,182,0.22f);
 rule("SectionRuleLeft",-216,-12,92,1,0.38f);
 rule("SectionRuleRight",216,-12,92,1,0.38f);
 for(int i=0;i<2;++i) {
  auto* rowNode=_m_ndContent->getChildByName("ConditionRow"+std::to_string(i));
  auto* sp=dynamic_cast<Boo::UISprite*>(rowNode->getComponent("UISprite"));
  sp->setColor(1.0f,1.0f,1.0f,0.40f);
  rule("ConditionRule",0,-119.0f-i*75.0f,516,1,0.17f);
 }
 // 顶部关闭按钮，底部按钮专门表达升级状态。
 auto* close=new Boo::Node2D("BtnClose");_m_ndPanel->addChild(close);
 close->setAnchor(0.5f,0.5f);close->setPosition(266,325,0);close->setSize(48,48);
 auto* closeSprite=dynamic_cast<Boo::UISprite*>(close->addComponent("UISprite"));
 SpriteResource::apply(closeSprite,"images/home/home-atlas.atlas#BtnClose.png",true);
 auto* closeButton=dynamic_cast<Boo::UIButton*>(close->addComponent("UIButton"));
 closeButton->setType(Boo::EUIButtonType::Scale);
 closeButton->setOnClickListener([this](Boo::FNodeTouchEvent&) {
  Boo::audioManager->playSound("audios/button.mp3");
  hide();
 });
 auto makeText = [this](const std::string& name,float x,float y,int size,const std::string& value) {
  auto* n = new Boo::Node2D(name); _m_ndContent->addChild(n);
  n->setAnchor(0.5f,0.5f); n->setPosition(x,y,0); n->setSize(520,40);
  auto* t=dynamic_cast<Boo::UIBMFontText*>(n->addComponent("UIBMFontText"));
  t->setBMFont("fonts/ink.fnt");t->setSize(size);t->setLineHeight(size);
  t->setColor(name=="RequirementTitle"?TextColors::White:TextColors::Normal);t->setText(value);
 };
 makeText("RequirementTitle",0,-12,36,"下一级升级条件");
 for(int i=0;i<2;++i) {
  makeText("Requirement"+std::to_string(i),-146,-90-i*75,33,"");
  makeText("RequirementState"+std::to_string(i),218,-90-i*75,29,"");
  makeText("RequirementValue"+std::to_string(i),55,-90-i*75,36,"");
 }
 makeText("UpgradeHint",0,-320,25,"");
 makeText("CoinOutput",64,52,27,"");
 auto* outputIcon=new Boo::Node2D("CoinOutputIcon");_m_ndContent->addChild(outputIcon);
 outputIcon->setAnchor(0.5f,0.5f);outputIcon->setPosition(38,52,0);outputIcon->setSize(28,28);
 auto* outputSprite=dynamic_cast<Boo::UISprite*>(outputIcon->addComponent("UISprite"));
 SpriteResource::apply(outputSprite,"images/icons/icons-atlas.atlas#icon-gold.png",true);

	// 退出：BtnExit (311x82) 偏下位置
	_m_ndExit = new Boo::Node2D("BtnExit");
	_m_ndContent->addChild(_m_ndExit);
	_m_ndExit->setPosition(0.0f, -270.0f, 0.0f);
	_m_ndExit->setSize(311.0f, 70.0f);
	_m_ndExit->setAnchor(0.5f, 0.5f);
	Boo::UISprite* exitSprite = dynamic_cast<Boo::UISprite*>(_m_ndExit->addComponent("UISprite"));
	if (exitSprite) {
		// exitSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(exitSprite, "images/home/home-atlas.atlas#BtnClick.png", true);
	}

	// ExitLabel：按钮文字"关闭"(fs55,#fff8ea)
	Boo::Node2D* exitLabelNode = new Boo::Node2D("ExitLabel");
	_m_ndExit->addChild(exitLabelNode);
	exitLabelNode->setPosition(-1.0f, -1.0f, 0.0f);
	exitLabelNode->setSize(220.0f, 80.0f);
	exitLabelNode->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText* exitLabelText = dynamic_cast<Boo::UIBMFontText*>(exitLabelNode->addComponent("UIBMFontText"));
	if (exitLabelText) {
		// exitLabelText->setMaterial("shader/ui.mtl");
		exitLabelText->setBMFont("fonts/ink.fnt");
		exitLabelText->setSize(55);
		exitLabelText->setLineHeight(55);
		exitLabelText->setColor(TextColors::Normal);
		exitLabelText->setText("关闭");
	}
	_m_ndExit->addComponent("UIButton");
	Boo::UIButton* exitBtn = dynamic_cast<Boo::UIButton*>(_m_ndExit->getComponent("UIButton"));
	exitBtn->setType(Boo::EUIButtonType::Scale);
	if (exitBtn) {
		exitBtn->setOnClickListener([this](Boo::FNodeTouchEvent& event) {
			Boo::audioManager->playSound("audios/button.mp3");
			const std::string name=_m_elementName=="Main"?"Home":_m_elementName;
            const int level=GlobalData::getElementLevel(name);
            const auto* hc=GlobalConfig::getHomeConfig(level);
            const auto* ec=GlobalConfig::getHomeElementConfig(name,level);
            const int cost=name=="Home"?(hc?hc->upgradeGold:-1):(ec?ec->upgradeGold:-1);
            if(cost<0 || !GlobalData::canUpgradeElement(name) || GlobalData::getPlayerGold()<cost) return;
            if(HomeEntity::homeUI){HomeEntity::homeUI->onElementUpgraded(name,level,level+1,cost);hide();}
		});
	}
}

void PopupElementMsg::_refreshRequirements(int level)
{
 const std::string name = _m_elementName == "Main" ? "Home" : _m_elementName;
 const bool home = name == "Home";
 const auto* hc = GlobalConfig::getHomeConfig(level);
 const auto* ec = GlobalConfig::getHomeElementConfig(name,level);
 const int maxLevel = home ? GlobalConfig::getMaxHomeLevel() : GlobalConfig::getMaxElementLevel(name);
 const bool configured = home ? hc != nullptr : ec != nullptr;
 const bool maxed = configured && level >= maxLevel;
 auto text = [this](const std::string& id,const std::string& value,const char* color) {
  auto* n=_m_ndContent->getChildByName(id);
  auto* t=dynamic_cast<Boo::UIBMFontText*>(n ? n->getComponent("UIBMFontText") : nullptr);
  if(t){
   t->setText(value);t->setColor(color);
   auto* node=dynamic_cast<Boo::Node2D*>(n);
   const float width=node->getSize().getWidth();
   const float available=id.find("RequirementState")==0?78.0f:id.find("RequirementValue")==0?190.0f:id.find("Requirement")==0&&id!="RequirementTitle"?150.0f:520.0f;
   const float scale=width>available?available/width:1.0f;
   node->setScale(scale,scale,1.0f);
   if(id=="CoinOutput") node->setPosition(64.0f+width*scale*0.5f,52.0f,0);
  }
 };
 // 产出配置单位为秒，每个冷却周期产出一枚金币，与离线产出结算一致。
 int outputCd=0,outputMax=0;
 const bool produces=GlobalConfig::getBuildingOutputConfig(name,level,outputCd,outputMax)
     && outputCd>0 && outputMax>0;
 text("CoinOutput",produces?"产出：每"+std::to_string(outputCd)+"秒1个":"产出：无",TextColors::Normal);
 auto row = [&](int i,const std::string& label,const std::string& value,bool ok) {
  text("Requirement"+std::to_string(i),label,TextColors::Normal);
  text("RequirementValue"+std::to_string(i),value,ok?TextColors::Positive:TextColors::Negative);
  text("RequirementState"+std::to_string(i),ok?"已达成":"未达成",ok?TextColors::Positive:TextColors::Normal);

 };
 for(int i=0;i<2;++i){text("Requirement"+std::to_string(i),"",TextColors::Normal);text("RequirementState"+std::to_string(i),"",TextColors::Normal);text("RequirementValue"+std::to_string(i),"",TextColors::Normal);}
 if(level<0 || !configured || maxed) {
  text("RequirementTitle",maxed?"建筑已满级":"建筑信息",TextColors::Normal);
  text("Requirement1",level<0?"建筑尚未解锁":maxed?"已达到当前最高等级":"暂无升级配置",TextColors::Normal);
  text("UpgradeHint","",TextColors::Normal);
  auto* label=dynamic_cast<Boo::UIBMFontText*>(_m_ndExit->getChildByName("ExitLabel")->getComponent("UIBMFontText"));
  label->setSize(46);label->setText(maxed?"已满级":"暂无升级");
  dynamic_cast<Boo::UISprite*>(_m_ndExit->getComponent("UISprite"))->setColor(1,1,1,0);
  label->setColor(TextColors::Normal);
  return;
 }
 text("RequirementTitle","下一级升级条件",TextColors::White);
 if(home) {
  const int player=GlobalData::getPlayerLevel()+1;
  row(0,"玩家等级",std::to_string(player)+" / "+std::to_string(hc->requirePlayerLevel)+"级",player>=hc->requirePlayerLevel);
 } else {
  const int homeLevel=GlobalData::getElementLevel("Home")+1;
  row(0,"宅院等级",std::to_string(homeLevel)+" / "+std::to_string(ec->requireHomeLevel)+"级",homeLevel>=ec->requireHomeLevel);
 }
 auto* prerequisiteIcon=dynamic_cast<Boo::UISprite*>(_m_ndContent->getChildByName("ConditionIcon0")->getComponent("UISprite"));
 SpriteResource::apply(prerequisiteIcon,home?"images/home/home-atlas.atlas#building-detail-person.png":"images/home/home-atlas.atlas#building-detail-house.png",false);
 const int cost=home?hc->upgradeGold:ec->upgradeGold;
 row(1,"升级金币",std::to_string(GlobalData::getPlayerGold())+" / "+std::to_string(cost),GlobalData::getPlayerGold()>=cost);
 text("UpgradeHint","",TextColors::Normal);
 const bool ready=GlobalData::canUpgradeElement(name)&&GlobalData::getPlayerGold()>=cost;
 auto* label=dynamic_cast<Boo::UIBMFontText*>(_m_ndExit->getChildByName("ExitLabel")->getComponent("UIBMFontText"));
 label->setSize(46);label->setText(ready?"升级":"条件未满足");
 auto* buttonSprite=dynamic_cast<Boo::UISprite*>(_m_ndExit->getComponent("UISprite"));
 SpriteResource::apply(buttonSprite,"images/home/home-atlas.atlas#BtnClick.png",false);
 buttonSprite->setColor(1,1,1,ready?1.0f:0.0f);
 label->setColor(ready?TextColors::White:TextColors::Normal);
}

void PopupElementMsg::_layoutIcon()
{
    layoutBuildingIcon(_m_ndIcon, -138.0f, _m_iconResource);
 if (_m_ndLevel) _m_ndLevel->setPosition(-25.0f,220.0f,0.0f);
}

// =========================================================================
// panel动画：show 当前->1.0，hide 当前->0.5(结束后隐藏节点)
// =========================================================================

void PopupElementMsg::_updatePanelAnim(float deltaTime)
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
