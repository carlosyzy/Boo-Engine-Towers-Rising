#include "game-build.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "../../game-entity.h"
#include "../game-map.h"
#include "../game-mgr.h"
#include "../ui/game-ui-life-bar.h"
#include "../../../global/global-config.h"
#include "../../../global/global-data.h"
#include <array>

namespace {
struct BuildingDisplaySize {
	float width;
	float height;
};

// Main0～Main11的完整画布尺寸（包含透明边距），按可见房屋宽300～360换算。
constexpr std::array<BuildingDisplaySize, 12> kBuildingDisplaySizes = {{
	{540.72f, 432.04f},
	{525.69f, 420.03f},
	{496.49f, 396.70f},
	{508.08f, 405.96f},
	{500.44f, 399.85f},
	{462.06f, 369.19f},
	{490.32f, 391.76f},
	{455.29f, 363.78f},
	{461.11f, 368.43f},
	{461.11f, 368.43f},
	{461.11f, 368.43f},
	{461.11f, 368.43f},
}};
}


GameBuild::GameBuild(std::string name, Boo::Node* node, std::string uuid)
	: GameActor(name, node, uuid)
	, _m_bodyNode(nullptr)
	, _m_sprite(nullptr)
	, _m_level(-1)
	, _m_deathDelay(0.0f)
	, _m_endTriggered(false)
{
	_m_baseType = EObjectType::Build;
	_m_displayName = "Build";
}

GameBuild::~GameBuild() {}

void GameBuild::OnAwake()
{
	GameActor::OnAwake();

	if (!_m_node) return;

	// 显示子节点：图片与完整画布尺寸由init按建筑等级设置。
	_m_bodyNode = new Boo::Node2D("Sprite");
	_m_bodyNode->setPosition(0.0f, 0.0f, 0.0f);
	_m_bodyNode->setAnchor(0.5f, 0.5f);
	_m_node->addChild(_m_bodyNode);
	

	_m_sprite = dynamic_cast<Boo::UISprite*>(_m_bodyNode->addComponent("UISprite"));
	if (_m_sprite) {
		_m_sprite->setSizeMode(Boo::ESizeMode::Custom);
	}
}

void GameBuild::OnEnable() {}

void GameBuild::Update(float deltaTime)
{
    if (!GameMgr::applyBattleTime(deltaTime)) return;
    // 建筑只报告死亡事件；经验球收取及失败界面由GameMgr统一编排。
    if (!_m_dead || _m_endTriggered) return;
    _m_deathDelay += deltaTime;
    if (_m_deathDelay < 1.0f) return;
    _m_endTriggered = true;
    if (auto* mgr = GameEntity::gameMgr) mgr->finishGame(false);
}

void GameBuild::LateUpdate(float deltaTime) {}

void GameBuild::OnDisable() {}

void GameBuild::OnDestroy()
{
	if (GameEntity::gameBuild == this) {
		GameEntity::gameBuild = nullptr;
	}
	_m_node = nullptr;
	_m_bodyNode = nullptr;
	_m_sprite = nullptr;
}

// 受击：血量已归零后不再结算(不扣血/不飘字/不刷新血条)，建筑保留
void GameBuild::beAttack(int damage, GameActor* attacker, bool applyAttackerBuffs, HitCrit crit, int extraBuffId)
{
	if (_m_hp <= 0) return;
	GameActor::beAttack(damage, attacker, applyAttackerBuffs, crit, extraBuffId);
}

// 初始化建筑：等级与血量，子节点显示对应等级的主屋图片(与主页home等级一致)
void GameBuild::init(int level, GameUILifeBar* lifeBar)
{
	_m_level = level;

	// 生命条：top节点下建筑绿色进度条(首次受击显示)
	setLifeBar(lifeBar);

	// 建筑最大生命等于入场时玩家基础生命，不含装备与局内加成。
	initStats(0, GlobalData::getPlayerHp(), 0);

	// 显示图片：与主页home等级对应的主屋图片
	if (_m_sprite) {
		// _m_sprite->setMaterial("shader/ui.mtl");
		_m_sprite->setTexture("images/element/Main" + std::to_string(level) + ".png");
	}
	// 已有12级建筑采用尺寸参考表；新增等级未配置时保留关卡布局尺寸。
	if (level >= 0 && level < static_cast<int>(kBuildingDisplaySizes.size())) {
		const auto& displaySize = kBuildingDisplaySizes[level];
		_m_node->setSize(displaySize.width, displaySize.height);
	}
	const Boo::Size& size = _m_node->getSize();
	_m_bodyNode->setSize(size.getWidth(), size.getHeight());

	// 朝向：建筑在地图右侧(x>0)时图片水平翻转(朝向地图中心)，左侧(x<=0)保持原样
	if (_m_bodyNode) {
		float scaleX = (_m_node->getPosition().getX() > 0.0f) ? -1.0f : 1.0f;
		_m_bodyNode->setScale(scaleX, 1.0f, 1.0f);
	}

	LOGI("[TowersRising:GameBuild]::init level=%d size=%.1fx%.1f", _m_level,
		_m_node->getSize().getWidth(), _m_node->getSize().getHeight());
}

// 血量归零：建筑不消失(节点保留显示，后续在此加特效)，仅隐藏血条
void GameBuild::_onDeath()
{
	if (_m_sprite) _m_sprite->setColor(0.45f, 0.45f, 0.45f, 1.0f);
	LOGI("[TowersRising:GameBuild]::_onDeath - Build hp zero (keep display)");
	if (_m_lifeBar) {
		_m_lifeBar->setBarVisible(false);
	}
}
