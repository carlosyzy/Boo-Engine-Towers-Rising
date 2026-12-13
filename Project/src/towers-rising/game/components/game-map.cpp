#include "game-ui.h"
#include "game-mgr.h"
#include "game-map.h"
#include "../../core/sprite-resource.h"
#include "ui/game-ui-life-bar.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-trail.h"
#include "player/game-player.h"
#include "monster/game-monster.h"
#include "build/game-build.h"
#include "player/game-player-skill.h"
#include "effect/ef-monster-hit.h"
#include "effect/ef-exp-ball.h"
#include "ui/game-ui-life-hint.h"
#include "../game-entity.h"
#include "../../global/global-config.h"
#include "../../global/global-data.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <random>

// 怪物出生参数

// 怪物攻击建筑物的判定距离(像素)
static const float kBuildAttackDist = 150.0f;

namespace {
constexpr float kRecoveryFlightTime = 0.36f / 0.7f;
constexpr float kRecoveryTrailLife = 0.16f;
constexpr float kWindWaveTime = 0.4f;
constexpr float kJudgmentZoom = 1.4f;
constexpr float kJudgmentFollowTime = 0.24f;

GameActor* recoveryRecipient(EObjectType type)
{
    if (type == EObjectType::Player) return GameEntity::gamePlayer;
    return GameEntity::gameBuild;
}
}


GameMap::GameMap(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_node(nullptr)
	, _m_bgNode(nullptr)
	, _m_rootNode(nullptr)
	, _m_dropNode(nullptr)
	, _m_topNode(nullptr)
	, _m_playerNode(nullptr)
	, _m_offsetX(0.0f)
	, _m_offsetY(0.0f)
	, _m_enterPlaying(false)
	, _m_enterSpeed(0.0f)
	, _m_enterFromX(0.0f)
	, _m_enterFromY(0.0f)
	, _m_enterToX(0.0f)
	, _m_enterToY(0.0f)
	, _m_spawnTimer(0.0f)
	, _m_spawnedCount(0)
	, _m_spawnStarted(false)
	, _m_waveIndex(-1)
	, _m_mapHalfW(1000.0f)
	, _m_mapHalfH(1000.0f)
	, _m_guideNode(nullptr)
	, _m_guideTime(0.0f)
	, _m_homeX(0.0f)
	, _m_homeY(0.0f)
{
}

GameMap::~GameMap() {}

void GameMap::OnAwake()
{
	GameEntity::gameMap = this;
	_m_node = dynamic_cast<Boo::Node2D*>(getNode());
	// 场景构建由GameLoad调用init()编排，OnAwake不做任何处理
}

// 初始化场景(由GameMgr调用)：构建关卡布局(玩家/建筑物)，怪物出生点仅记录不开始刷怪
void GameMap::init()
{
    if (_m_initialized) return;
	_loadLevel();
    _m_initialized = true;
}

// 获取锁定玩家的地图偏移：玩家处于屏幕中心时的offset(与玩家跟随逻辑一致，已钳制)
void GameMap::getLockPlayerOffset(float& outX, float& outY)
{
	GamePlayer* player = GameEntity::gamePlayer;
	float x = player ? -player->getPosX() : 0.0f;
	float y = player ? -player->getPosY() : 0.0f;
	_clampOffset(x, y);
	outX = x;
	outY = y;
}

// 进入游戏过场：以1秒1000像素的速度把地图从当前偏移移到锁定玩家偏移(带钳制)
void GameMap::enterGame(float duration, std::function<void()> callback)
{
	_m_enterCallback = std::move(callback);
	// 目标：玩家处于屏幕中心时的offset(已钳制)
	getLockPlayerOffset(_m_enterToX, _m_enterToY);
	_m_enterFromX = _m_offsetX;
	_m_enterFromY = _m_offsetY;

	// 地图一半1000像素，duration秒移动最大值 → 速度=1000/duration像素每秒
	float d = duration > 0.0f ? duration : 1.0f;
	_m_enterSpeed = 1000.0f / d;
	_m_enterPlaying = true;
}

int GameMap::getRemainingMonsterCount() const
{
    return static_cast<int>(_m_spawnQueue.size()) - _m_spawnedCount
        + static_cast<int>(GameEntity::gameMonsters.size());
}

// 开始指定回合刷怪(由GameMgr在加成选择确认后调用)：
// 构建该波出生队列并启动计时(引导线随各出生点怪物出生创建/全部死亡移除，此处不处理)
void GameMap::startWave(int waveIndex)
{
	if (waveIndex < 0 || waveIndex >= (int)_m_waves.size()) {
		LOGW("[TowersRising:GameMap]::startWave invalid waveIndex=%d (waves=%d)", waveIndex, (int)_m_waves.size());
		return;
	}
	_m_waveIndex = waveIndex;
	_buildWaveQueue(waveIndex);
	_m_spawnStarted = true;
    if(GameEntity::gameUI) GameEntity::gameUI->showTips("第"+std::to_string(waveIndex+1)+"波 · "+GlobalConfig::waveName(waveIndex+1));
	LOGI("[TowersRising:GameMap]::startWave %d (round=%d, queued=%d)",
	     waveIndex, waveIndex + 1, (int)_m_spawnQueue.size());
}

void GameMap::OnEnable() {}

// 帧更新：进入游戏过场(地图向锁定玩家偏移匀速移动) + 怪物出生计时
void GameMap::Update(float deltaTime)
{
    if (!GameMgr::applyBattleTime(deltaTime)) return;
    if (!_m_initialized) return;
	// 进入游戏过场：向锁定玩家的offset匀速移动，到达后结束
	if (_m_enterPlaying) {
		float dx = _m_enterToX - _m_offsetX;
		float dy = _m_enterToY - _m_offsetY;
		float dist = std::sqrt(dx * dx + dy * dy);
		float step = _m_enterSpeed * deltaTime;
		if (dist <= step) {
			// 到达：贴齐目标，过场结束
			setOffset(_m_enterToX, _m_enterToY);
			_m_enterPlaying = false;
            auto callback = std::move(_m_enterCallback);
            _m_enterCallback = nullptr;
            if (callback) callback();
		} else {
			setOffset(_m_offsetX + dx / dist * step, _m_offsetY + dy / dist * step);
		}
	}

	// 怪物引导箭头动画(创建后持续播放)
	if (_m_guideNode) {
		_updateGuideAnim(deltaTime);
	}

	if (GameEntity::gameState != EGameState::Gaming || !_m_spawnStarted) return;
	if (GameEntity::gameBuild && !GameEntity::gameBuild->isAlive()) return;
	if (_m_spawnedCount >= (int)_m_spawnQueue.size()) return;

	_m_spawnTimer += deltaTime;
	while (_m_spawnedCount < (int)_m_spawnQueue.size() &&
	       _m_spawnQueue[_m_spawnedCount].delay <= _m_spawnTimer) {
		_spawnMonster(_m_spawnQueue[_m_spawnedCount++]);
	}
}

// 每帧按y坐标对root子节点从大到小排序，实现动态遮挡层级(y值越大越靠前)
void GameMap::LateUpdate(float deltaTime)
{
    if (!GameMgr::applyBattleTime(deltaTime)) return;
    _updateBuffEffects(deltaTime);
	if (!_m_rootNode) return;

	std::vector<Boo::Node*>& children = _m_rootNode->getChildren();
	std::sort(children.begin(), children.end(), [](Boo::Node* a, Boo::Node* b) {
		Boo::Node2D* na = dynamic_cast<Boo::Node2D*>(a);
		Boo::Node2D* nb = dynamic_cast<Boo::Node2D*>(b);
		float ya = na ? na->getPosition().getY() : 0.0f;
		float yb = nb ? nb->getPosition().getY() : 0.0f;
		return ya > yb;
	});
}

void GameMap::OnDisable() {}

void GameMap::OnDestroy()
{
    _m_enterCallback = nullptr;
	if (GameEntity::gameMap == this) {
		GameEntity::gameMap = nullptr;
	}
	// 受击特效节点为top子节点，随地图节点一起销毁，这里只清空对象池引用
	_m_hitEffects.clear();
    _m_recoveryBeams.clear();
    _m_windWaves.clear();
	// 引导箭头为guide层子节点，随地图节点一起销毁，只清空引用
	_m_nestGuides.clear();
	_m_nestMonsters.clear();
	_m_monsterNest.clear();
	_m_guideNode = nullptr;
}

// 加载关卡数据并构建场景：关卡id=GlobalData::gameLevel，对应level-data.json levels数组下标(0开始)
// 结构：bg(背景) -> root(玩家/怪物/建筑物，动态层级) -> top(顶层预留)
// 布局取自level-data(bg/home/player/nests)，波次与BOSS数据仅记录，由startWave按回合消费
void GameMap::_loadLevel()
{
	if (!_m_node) return;

	const LevelData& level = GlobalConfig::getLevelData(GlobalData::gameLevel);

	// 固定结构：背景 → 引导层 → 掉落层 → root → top
	// 注：UI按节点提交顺序绘制，引导层须在bg与root之间创建才能画在两者之间
	_createBgNode(level.bgWidth, level.bgHeight);
	_createGuideNode();
	_createDropNode();
	_createRootNode();
	_createTopNode();

	// 背景：图片来自level-data bg
	Boo::UISprite* sprite = dynamic_cast<Boo::UISprite*>(_m_bgNode->getComponent("UISprite"));
	if (sprite && !level.bgImg.empty()) {
		// sprite->setMaterial("shader/ui.mtl");
		sprite->setTexture("images/game/" + level.bgImg);
	}

	// 玩家：初始位置来自level-data player
	_createPlayerNode(level.playerX, level.playerY);

	// 建筑：位置与尺寸来自level-data home
	_createBuildNode(level.homeX, level.homeY, level.homeWidth, level.homeHeight);

	// 出生点：nest名 → 坐标
	_m_nestPos.clear();
	for (const LevelDataNest& nest : level.nests) {
		_m_nestPos[nest.nest] = std::make_pair(nest.x, nest.y);
	}

    _m_waves = level.waves;
    LOGI("[TowersRising:GameMap]::level=%s nests=%d waves=%d",level.map.c_str(),
         (int)_m_nestPos.size(),(int)_m_waves.size());

	// 出生队列由GameMgr调用startWave()后才开始构建与计时
}

// 背景节点：底层，尺寸来自level-data bg，图片由_loadLevel设置
void GameMap::_createBgNode(float width, float height)
{
	if (!_m_node) return;

	// 地图半宽半高(偏移钳制用)，尺寸无效时回退2000x2000
	_m_mapHalfW = width > 0.0f ? width * 0.5f : 1000.0f;
	_m_mapHalfH = height > 0.0f ? height * 0.5f : 1000.0f;

	_m_bgNode = new Boo::Node2D("ndBg");
	_m_bgNode->setPosition(0.0f, 0.0f, 0.0f);
	_m_bgNode->setSize(_m_mapHalfW * 2.0f, _m_mapHalfH * 2.0f);
	_m_bgNode->setAnchor(0.5f, 0.5f);
	_m_node->addChild(_m_bgNode);
	_m_bgNode->addComponent("UISprite");
}

// 引导层节点：怪物引导箭头挂载层，创建顺序在bg与root之间(UI按提交顺序绘制，z不参与排序)
void GameMap::_createGuideNode()
{
	if (!_m_node || _m_guideNode) return;

	_m_guideNode = new Boo::Node2D("ndGuide");
	_m_guideNode->setPosition(0.0f, 0.0f, 0.2f);
	_m_node->addChild(_m_guideNode);
}

// 掉落层与root/top同级，局部原点一致，只改变绘制顺序。
void GameMap::_createDropNode()
{
	if (!_m_node) return;
	_m_dropNode = new Boo::Node2D("ndDrop");
	_m_dropNode->setPosition(0.0f, 0.0f, 0.3f);
	_m_node->addChild(_m_dropNode);
}

// root节点：玩家、怪物、建筑物统一挂载在此(z=0.5)，按y坐标动态调整层级
void GameMap::_createRootNode()
{
	if (!_m_node) return;

	_m_rootNode = new Boo::Node2D("ndRoot");
	_m_rootNode->setPosition(0.0f, 0.0f, 0.5f);
	_m_node->addChild(_m_rootNode);
}

// top节点：顶层(z=10)，后续用于显示其他内容
void GameMap::_createTopNode()
{
	if (!_m_node) return;

	_m_topNode = new Boo::Node2D("ndTop");
	_m_topNode->setPosition(0.0f, 0.0f, 10.0f);
	_m_node->addChild(_m_topNode);
	auto* petals = new Boo::Node2D("BattlePetals");
	_m_topNode->addChild(petals);
	petals->addComponent("HomeMapAmbient");
}

// 玩家节点：root子节点，位置来自布局，z按y动态层级
void GameMap::_createPlayerNode(float x, float y)
{
	if (!_m_rootNode) return;

	_m_playerNode = new Boo::Node2D("ndPlayer");
	_m_playerNode->setPosition(x, y, 0);
	_m_playerNode->setSize(64.0f, 64.0f);
	_m_playerNode->setAnchor(0.5f, 0.5f);
	_m_rootNode->addChild(_m_playerNode);
	_m_playerNode->addComponent("GamePlayer");

	// 配置玩家默认角色与武器(id对应配置表Player/Weapon)
	GamePlayer* player = dynamic_cast<GamePlayer*>(_m_playerNode->getComponent("GamePlayer"));
	if (player) {
		// 进对局：清零局内game加成(仅当局有效，每局重新累积)
		// 生命条：top节点下玩家红色进度条70x10(默认隐藏，首次受击显示)
		GameUILifeBar* lifeBar = _createLifeBar(_m_playerNode, false);
		if (lifeBar) {
			lifeBar->setBarSize(70.0f, 10.0f);
		}
		// 角色：取当前绑定角色(角色弹窗"使用"后写入GlobalData::playerRoleId，默认取配表首个已解锁角色)
		player->initRole(GlobalData::playerRoleId, lifeBar);
		player->initWeapon(GlobalData::playerWeaponId);
	}
}

// 生命条节点：top子节点，默认隐藏(首次受击激活)，跟随实体位置
// green=true绿色(建筑物)，false红色(玩家/怪物)
GameUILifeBar* GameMap::_createLifeBar(Boo::Node2D* owner, bool green)
{
	if (!_m_topNode || !owner) return nullptr;

	Boo::Node2D* barNode = new Boo::Node2D("ndLifeBar");
	_m_topNode->addChild(barNode);
	barNode->addComponent("GameUILifeBar");
	GameUILifeBar* bar = dynamic_cast<GameUILifeBar*>(barNode->getComponent("GameUILifeBar"));
	if (!bar) {
		barNode->destroy();
		return nullptr;
	}
	bar->init(owner, green);
	// 默认隐藏：首次受击时由GameUILifeBar::setHp激活显示
	barNode->setActive(false);
	return bar;
}

// 建筑节点：root子节点，位置/尺寸来自level-data home，绑定GameBuild组件
void GameMap::_createBuildNode(float x, float y, float width, float height)
{
	if (!_m_rootNode) return;

	Boo::Node2D* buildNode = new Boo::Node2D("ndBuild");
	buildNode->setPosition(x, y, 0);
	buildNode->setSize(width, height);
	buildNode->setAnchor(0.5f, 0.5f);
	_m_rootNode->addChild(buildNode);
	// 记录建筑物坐标(怪物引导箭头终点)
	_m_homeX = x;
	_m_homeY = y;
	buildNode->addComponent("GameBuild");
	// 生命条：top节点下建筑红色进度条(默认隐藏，首次受击显示)，位置=建筑坐标+150
	GameBuild* build = dynamic_cast<GameBuild*>(buildNode->getComponent("GameBuild"));
	if (build) {
		GameUILifeBar* lifeBar = _createLifeBar(buildNode, false);
		if (lifeBar) {
			lifeBar->setCustomOffsetY(150.0f);
		}
		build->init(GlobalData::getElementLevel("Home"), lifeBar);
	}
	GameEntity::gameBuild = build;
}

// 每局保留种类及数量，波次递增；同种怪物始终从同一个出生点生成。
void GameMap::_buildWaveQueue(int waveIndex)
{
    _m_spawnQueue.clear();_m_spawnedCount=0;_m_spawnTimer=0;
    if(waveIndex<0 || waveIndex>=static_cast<int>(_m_waves.size()) || _m_nestPos.empty()) return;
    static std::mt19937 random(std::random_device{}());
    if (waveIndex == 0) {_m_monsterGroups.clear();_m_monsterNests.clear();}
    const auto monsters=GlobalConfig::rollWaveMonsters(_m_waves[waveIndex],random,
        _m_monsterGroups,GlobalData::getPlayerHp(),GlobalData::gameLevel);
    std::vector<std::string> nests;
    for (const auto& nest : _m_nestPos) nests.push_back(nest.first);
    // map按名称排序，已有类型跨波保持原出生点。
    std::map<std::string,int> counts;
    for(size_t i=0;i<monsters.size();++i) {
        const auto& monster=monsters[i];
        auto found = _m_monsterNests.find(monster.id);
        if (found == _m_monsterNests.end()) {
            const auto nestIndex = _m_monsterNests.size() % nests.size();
            found = _m_monsterNests.emplace(monster.id,nests[nestIndex]).first;
        }
        const auto& nest=found->second;
        const auto& pos=_m_nestPos.at(nest);
        const float delay=counts[nest]++*GlobalConfig::waveSpawnInterval(waveIndex+1);
        _m_spawnQueue.push_back({monster.id,nest,pos.first,pos.second,delay,monster.hp,monster.attack});
    }
    std::stable_sort(_m_spawnQueue.begin(),_m_spawnQueue.end(),[](const MonsterSpawn& a,const MonsterSpawn& b){return a.delay<b.delay;});
}

// 出生一只怪物：出生位置在规则指定半径内随机(圆盘均匀分布)，
// 登记所属出生点(存活列表)，该出生点首次出生时创建引导线；
// hp/atk 为按关卡推荐战力与玩家基础生命计算的实例属性
void GameMap::_spawnMonster(const MonsterSpawn& sp)
{
	if (!_m_rootNode) return;

	// 随机角度 + sqrt(均匀)半径保证圆盘内均匀分布。
	static std::mt19937 rng(std::random_device{}());
	std::uniform_real_distribution<float> distAngle(0.0f, 6.28318530718f);   // [0, 2π)
	std::uniform_real_distribution<float> distRadius(0.0f, 1.0f);
	float ang = distAngle(rng);
	float rad = std::sqrt(distRadius(rng)) * GlobalConfig::rule("spawn_radius");
	float px = sp.x + std::cos(ang) * rad;
	float py = sp.y + std::sin(ang) * rad;

    // 高度不再取含透明边缘的整张贴图；扩大散布后限制在地图内。
    const MonsterConfig* spawnConfig = GlobalConfig::getMonsterConfig(sp.monsterId);
    if(spawnConfig && spawnConfig->type==2) py-=32.0f;
    const float extent=GlobalConfig::rule("map_half_extent");
    px=std::clamp(px,-extent,extent);py=std::clamp(py,-extent,extent);

	Boo::Node2D* monNode = new Boo::Node2D("ndMonster" + std::to_string(_m_spawnedCount));
	monNode->setPosition(px, py, py * 0.001f);
	monNode->setAnchor(0.5f, 0.5f);
	_m_rootNode->addChild(monNode);

	GameMonster* monster = dynamic_cast<GameMonster*>(monNode->addComponent("GameMonster"));
	if (monster) {
		// 生命条：top节点下怪物红色进度条70x10(默认隐藏，首次受击显示)；
		// 当前关卡配置的BOSS血条放大1.5倍(105x15)
		GameUILifeBar* lifeBar = _createLifeBar(monNode, false);
		if (lifeBar) {
			const auto* config = GlobalConfig::getMonsterConfig(sp.monsterId);
			if (config && config->isBoss) {
				lifeBar->setBarSize(105.0f, 15.0f);
			} else {
				lifeBar->setBarSize(70.0f, 10.0f);
			}
		}
		monster->init(sp.monsterId, lifeBar, sp.hpOverride, sp.atkOverride);
	}
	GameEntity::addMonster(monster);

	// 登记所属出生点：怪物全部死亡时移除该出生点引导线
	if (monster) {
		_m_nestMonsters[sp.nest].push_back(monster);
		_m_monsterNest[monster] = sp.nest;
		// 该出生点引导线不存在时创建(首只怪物出生时)
		if (_m_nestGuides.find(sp.nest) == _m_nestGuides.end()) {
			_createGuideForNest(sp.nest, sp.x, sp.y);
		}
	}
}

// 怪物死亡通知(由GameMonster::_onDeath调用)：
// 从所属出生点存活列表移除，该点怪物全部死亡时移除其引导线
void GameMap::onMonsterDead(GameMonster* monster)
{
	if (!monster) return;

	// 反查所属出生点
	auto nestIt = _m_monsterNest.find(monster);
	if (nestIt == _m_monsterNest.end()) return;
	std::string nest = nestIt->second;
	_m_monsterNest.erase(nestIt);

	// 从存活列表移除
	auto& monsters = _m_nestMonsters[nest];
	for (auto it = monsters.begin(); it != monsters.end(); it++) {
		if (*it == monster) {
			monsters.erase(it);
			break;
		}
	}

	// 该出生点怪物全部死亡：移除引导线
	if (monsters.empty()) {
		_m_nestMonsters.erase(nest);
		_destroyGuideForNest(nest);
		LOGI("[TowersRising:GameMap]::nest %s monsters all dead, guide removed", nest.c_str());
	}
}

// 创建出生点→建筑物引导线：起点为出生点坐标，朝向建筑物，
// 沿路径每50像素一个箭头(默认朝右图片，旋转到路径方向)，已存在则跳过
void GameMap::_createGuideForNest(const std::string& nest, float sx, float sy)
{
	if (!_m_guideNode || _m_nestGuides.find(nest) != _m_nestGuides.end()) return;

	static const float kArrowGap = 50.0f;  // 箭头间隔(像素)
	static const float kArrowSize = 64.0f; // 箭头基准尺寸(动画基础0.7倍)

	NestGuide guide;

	float dx = _m_homeX - sx;
	float dy = _m_homeY - sy;
	float dist = std::sqrt(dx * dx + dy * dy);
	if (dist > kArrowGap + kBuildAttackDist) { // 太近不画
		// 单位方向与朝向角(图像默认朝右，与武器/箭头朝向公式一致)
		float ux = dx / dist;
		float uy = dy / dist;
		float angle = std::atan2(dy, dx) * (180.0f / 3.14159265358979323846f);

		// 从距起点1个间隔开始，到建筑物攻击范围(kBuildAttackDist)为止，不与建筑重叠
		float maxDist = dist - kBuildAttackDist;
		int count = (int)(maxDist / kArrowGap);
		for (int i = 1; i <= count; i++) {
			float d = kArrowGap * i;
			Boo::Node2D* nd = new Boo::Node2D("ndGuideArrow");
			nd->setPosition(sx + ux * d, sy + uy * d, 0.0f);
			nd->setSize(kArrowSize * 0.7f, kArrowSize * 0.7f);
			nd->setAnchor(0.5f, 0.5f);
			nd->setAngle(angle);
			_m_guideNode->addChild(nd);
			Boo::UISprite* sprite = dynamic_cast<Boo::UISprite*>(nd->addComponent("UISprite"));
			if (sprite) {
				// sprite->setMaterial("shader/ui.mtl");
				SpriteResource::apply(sprite, "images/game/game-atlas.atlas#icon-monster-guide.png");
			}

			guide.arrows.push_back(nd);
			guide.phases.push_back((float)i); // 相位=路径索引，波沿路径向建筑传播
		}
	}

	_m_nestGuides[nest] = guide;
	LOGI("[TowersRising:GameMap]::guide created for nest %s (%d arrows)", nest.c_str(), (int)guide.arrows.size());
}

// 移除出生点引导线：销毁该线全部箭头节点
void GameMap::_destroyGuideForNest(const std::string& nest)
{
	auto it = _m_nestGuides.find(nest);
	if (it == _m_nestGuides.end()) return;

	for (Boo::Node2D* nd : it->second.arrows) {
		if (nd) nd->destroy();
	}
	_m_nestGuides.erase(it);
}

// 引导箭头动画：仅缩放脉动(角度创建时固定不变)，波峰从出生点向建筑物传播
void GameMap::_updateGuideAnim(float deltaTime)
{
	static const float kWaveSpeed = 5.0f;  // 波传播速度
	static const float kPhaseStep = 0.9f;  // 相邻箭头相位差
	static const float kBaseScale = 0.7f;  // 基础缩放(0.7倍)
	static const float kAmp = 0.35f;       // 振幅(0.7~1.05倍)

	_m_guideTime += deltaTime;
	for (auto& guideIt : _m_nestGuides) {
		NestGuide& guide = guideIt.second;
		for (size_t i = 0; i < guide.arrows.size(); i++) {
			Boo::Node2D* nd = guide.arrows[i];
			if (!nd) continue;
			float wave = 0.5f + 0.5f * std::sin(_m_guideTime * kWaveSpeed - guide.phases[i] * kPhaseStep);
			float s = kBaseScale + kAmp * wave;
			nd->setScale(s, s, 1.0f);
		}
	}
}

/**
 * @brief 统一创建技能入口：按武器id分发到对应技能的创建函数
 * 技能参数(发射物)取自武器内嵌skill配置，不再读Skill表
 */
GamePlayerSkill* GameMap::spawnSkill(int weaponId, const SkillConfig* skill, GameActor* attacker, GameMonster* target,
                         float startX, float startY, int damageOverride, float sizeScale, EPlayerAttackSource type)
{
	if (!_m_rootNode || !attacker || !target || !skill) return nullptr;

    // 当前Weapon表中的弓共用箭的行为，各自使用配表的发射物资源。
    if (!GlobalConfig::getWeaponConfig(weaponId)) return nullptr;
    return spawnArrowSkill(skill, attacker, target, startX, startY, damageOverride, sizeScale, type);
}

/**
 * @brief 创建技能箭节点：作为top子节点，挂载GamePlayerSkill组件并初始化,玩家调用
 * @param skill 技能配置(武器内嵌skill字段)
 * @param attacker 攻击者(战斗单位)
 * @param target 目标怪物
 */
GamePlayerSkill* GameMap::spawnArrowSkill(const SkillConfig* skill, GameActor* attacker, GameMonster* target,
                              float startX, float startY, int damageOverride, float sizeScale, EPlayerAttackSource type)
{
	if (!_m_topNode || !attacker || !target) return nullptr;

	Boo::Node2D* skillNode = new Boo::Node2D("ndArrowArrow");
	_m_topNode->addChild(skillNode);

	// 技能起始位置：优先使用传入的位置(如武器中心点)；
	// 未传入(NAN)时回退到攻击者所在位置
	if (std::isnan(startX) || std::isnan(startY)) {
		return nullptr;
	}
	skillNode->setPosition(startX, startY, 0);
	GamePlayerSkill* arrow = dynamic_cast<GamePlayerSkill*>(skillNode->addComponent("GamePlayerSkill"));
	if (arrow) {
		arrow->init(skill, attacker, target, damageOverride, sizeScale, type);
		// 所有箭直线飞行；普通箭按发射时攻击范围的1.5倍限制距离。
		arrow->setStraight(true);
		GamePlayer* player = dynamic_cast<GamePlayer*>(attacker);
		arrow->setMaxFlyDistance(player ? player->getAttackRange() * 1.5f : 700.0f);
		if (player && player->isPierceEnabled()) {
			arrow->setPierce(GlobalConfig::rule("map_half_extent"));
		}
	}
	return arrow;
}

// 接收虚拟摇杆状态，传递给玩家组件更新状态
void GameMap::onJoystickChanged(float offsetX, float offsetY)
{
	GamePlayer* player = GameEntity::gamePlayer;
	if (player) {
        if (isJudgmentActive()) player->setMoveState(0.0f, 0.0f);
        else player->setMoveState(offsetX, offsetY);
	}
}

/**
 * @brief 创建受击特效入口(对象池复用)
 * 优先查找未播放中的特效复用；找不到时创建新的特效节点(top子节点，挂EfMonsterHit)。
 * 特效节点常驻不销毁，播放完毕由组件置为未播放状态等待下次复用。
 */
void GameMap::spawnHitEffect(float x, float y, EObjectType type, int buffId)
{
	if (!_m_topNode) return;

	// 对象池：优先复用未播放中的特效
	EfMonsterHit* effect = nullptr;
	for (EfMonsterHit* ef : _m_hitEffects) {
		if (ef && !ef->isPlaying()) {
			effect = ef;
			break;
		}
	}

	// 无空闲特效：创建新的(top子节点，绑定EfMonsterHit组件)
	if (!effect) {
		Boo::Node2D* efNode = new Boo::Node2D("ndEfMonsterHit");
		efNode->setAnchor(0.5f, 0.5f);
		_m_topNode->addChild(efNode);
		effect = dynamic_cast<EfMonsterHit*>(efNode->addComponent("EfMonsterHit"));
		if (!effect) {
			efNode->destroy();
			return;
		}
		_m_hitEffects.push_back(effect);
	}

	// 定位并播放
	Boo::Node2D* efNode = dynamic_cast<Boo::Node2D*>(effect->getNode());
	if (efNode) {
		efNode->setPosition(x, y, 0.0f);
	}
	effect->play(buffId, type == EObjectType::Monster);
}

// 创建经验球掉落：每球从怪物销毁位置向上弹出后落至偏左/偏右位置静止
void GameMap::spawnExpBalls(float x, float y, int count, const RewardItem& extraReward)
{
	if (!_m_dropNode || count <= 0) return;
	// Replace one of this monster's existing balls, never create an additional ball.
    const int rewardIndex = extraReward.id > 0 && extraReward.num > 0 ? std::rand() % count : -1;
	for (int i = 0; i < count; i++) {
		Boo::Node2D* ballNode = new Boo::Node2D("ndEfExpBall");
		ballNode->setAnchor(0.5f, 0.5f);
		_m_dropNode->addChild(ballNode);
		EfExpBall* ball = dynamic_cast<EfExpBall*>(ballNode->addComponent("EfExpBall"));
		if (!ball) {
			ballNode->destroy();
			continue;
		}
		ball->init(x, y);
		if (i == rewardIndex) ball->setReward(extraReward);
		_m_expBalls.push_back(ball);
		if (GameEntity::gameState == EGameState::Result) ball->flyToPlayer();
	}
}

// 场上所有经验球开始飞向玩家(到达后自行销毁并从列表移除)
void GameMap::flyAllExpBalls()
{
	// A missing player can destroy a ball synchronously and remove it from the live list.
    const auto balls = _m_expBalls;
	for (EfExpBall* ball : balls) {
		if (ball) {
			ball->flyToPlayer();
		}
	}
}

// 从经验球列表移除(球销毁时由EfExpBall::OnDestroy回调)
void GameMap::removeExpBall(EfExpBall* ball)
{
	if (!ball) return;
	auto it = std::find(_m_expBalls.begin(), _m_expBalls.end(), ball);
	if (it != _m_expBalls.end()) {
		_m_expBalls.erase(it);
	}
}

void GameMap::spawnRecoveryBeams(float x, float y)
{
    if (!_m_topNode) return;
    for (auto type : {EObjectType::Player, EObjectType::Build}) {
        auto* recipient = recoveryRecipient(type);
        if (!recipient || !recipient->isAlive() || !recipient->getNode2D()) continue;

        auto* node = new Boo::Node2D("RecoveryBeam");
        node->setPosition(x, y, 0.0f);
        _m_topNode->addChild(node);
        auto* trail = dynamic_cast<Boo::UITrail*>(node->addComponent("BattleTrail"));
        if (!trail) {
            node->destroy();
            continue;
        }
        trail->setWidth(12);
        trail->setLifeTime(kRecoveryTrailLife);
        trail->setTexture("images/game/trail-white.png");
        trail->setColor(1.0f, 0.15f, 0.15f, 1.0f);
        trail->play();
        _m_recoveryBeams.push_back({node, type, x, y});
    }
}

void GameMap::triggerWindWave(float x, float y, float directionX, float directionY)
{
    const float radiusX = static_cast<float>(GlobalConfig::buffValue(kBuffIdWind, "range"));
    constexpr float radiusY = 120.0f;
    if (radiusX <= 0.0f) return;
    for (auto* monster : GameEntity::gameMonsters) {
        if (!monster || !monster->isAlive() || !monster->getNode2D()) continue;
        const auto& pos = monster->getNode2D()->getPosition();
        const float dx = pos.getX() - x;
        const float dy = pos.getY() - y;
        const float distSquared = dx * dx + dy * dy;
        const float ellipseX = dx / radiusX;
        const float ellipseY = dy / radiusY;
        if (ellipseX * ellipseX + ellipseY * ellipseY > 1.0f) continue;
        if (distSquared > 0.0001f) {
            const float distance = std::sqrt(distSquared);
            monster->applyWindStun(dx / distance, dy / distance);
        } else {
            monster->applyWindStun(directionX, directionY);
        }
    }

    // 地面效果与出怪指引同层，让怪物和角色始终绘制在它上方。
    if (!_m_guideNode) return;
    auto* node = new Boo::Node2D("WindWave");
    node->setAnchor(0.5f, 0.5f);
    node->setPosition(x, y, 0.0f);
    node->setSize(radiusX * 2.0f, radiusY * 2.0f);
    node->setScale(0.18f, 0.18f, 1.0f);
    _m_guideNode->addChild(node);
    auto* sprite = dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"));
    if (!sprite) {
        node->destroy();
        return;
    }
    sprite->setSizeMode(Boo::ESizeMode::Custom);
    SpriteResource::apply(sprite, "images/effect/ef-buff-3006/ef-buff-3006-atlas.atlas#enemy-buff-wind-wave.png");
    _m_windWaves.push_back({node, sprite});
}

void GameMap::_updateBuffEffects(float deltaTime)
{
    const bool finished = GameEntity::gameState == EGameState::Result;
    std::erase_if(_m_recoveryBeams, [deltaTime, finished](RecoveryBeam& beam) {
        if (finished) {
            beam.node->destroy();
            return true;
        }

        const float previous = beam.elapsed;
        beam.elapsed += deltaTime;
        if (previous < kRecoveryFlightTime) {
            auto* recipient = recoveryRecipient(beam.recipient);
            if (!recipient || !recipient->isAlive() || !recipient->getNode2D()) {
                beam.node->destroy();
                return true;
            }
            const auto& pos = recipient->getNode2D()->getPosition();
            const float t = std::min(1.0f, beam.elapsed / kRecoveryFlightTime);
            const float bend = beam.recipient == EObjectType::Player ? 48.0f : -48.0f;
            beam.node->setPosition(std::lerp(beam.fromX, pos.getX(), t),
                std::lerp(beam.fromY, pos.getY(), t) + bend * 4.0f * t * (1.0f - t), 0.0f);
            if (t >= 1.0f) {
                const double ratio = GlobalConfig::buffValue(kBuffIdLeech, "leech_ratio");
                recipient->recoverHp(static_cast<int>(std::ceil(recipient->getMaxHp() * ratio - 1e-6)));
            }
        }
        if (beam.elapsed < kRecoveryFlightTime + kRecoveryTrailLife) return false;
        beam.node->destroy();
        return true;
    });

    std::erase_if(_m_windWaves, [deltaTime, finished](WindWave& wave) {
        wave.elapsed += deltaTime;
        if (finished || wave.elapsed >= kWindWaveTime) {
            wave.node->destroy();
            return true;
        }
        const float t = wave.elapsed / kWindWaveTime;
        const float scale = 0.18f + 0.82f * t * (2.0f - t);
        wave.node->setScale(scale, scale, 1.0f);
        wave.sprite->setAlpha(1.0f - t * t);
        return false;
    });
}

// 生命变化显示数字提示，受伤暴击附带暴击文字。
void GameMap::spawnLifeHint(float x, float y, int value, EObjectType type, bool add, bool crit, bool dodge)
{
	if (!_m_topNode) return;

	Boo::Node2D* numNode = new Boo::Node2D("ndLifeHint");
	numNode->setAnchor(0.5f, 0.5f);
	numNode->setPosition(x, y, 0.0f);
	_m_topNode->addChild(numNode);

	GameUILifeHint* lifeHint = dynamic_cast<GameUILifeHint*>(numNode->addComponent("GameUILifeHint"));
	if (!lifeHint) {
		numNode->destroy();
		return;
	}
	lifeHint->init(value, type, add, crit, dodge);
}

// 地图偏移钳制到可视范围：地图尺寸来自level-data bg，可视区域宽720、高按1600(全面屏，避免上下黑边)；
// zoom为地图缩放(裁决跟拍时>1)，可视半宽按zoom折算，缩放状态下同样保证地图不出屏幕
void GameMap::_clampOffset(float& x, float& y, float zoom)
{
	static const float kViewHalfW = 360.0f;  // 720/2
	static const float kViewHalfH = 800.0f;  // 1600/2

	// 偏移钳制后，玩家离中心超过可视半宽时地图停止移动，玩家继续走向地图边界
	float maxX = _m_mapHalfW - kViewHalfW / zoom;
	float maxY = _m_mapHalfH - kViewHalfH / zoom;
	if (x < -maxX) x = -maxX;
	if (x > maxX) x = maxX;
	if (y < -maxY) y = -maxY;
	if (y > maxY) y = maxY;
}

bool GameMap::isJudgmentSlow() const
{
    return _m_judgmentPhase == JudgmentPhase::Follow || _m_judgmentPhase == JudgmentPhase::Impact;
}

void GameMap::beginJudgment(Boo::Node2D* arrow, GameMonster* target)
{
    _m_judgmentArrow = arrow;
    _m_judgmentTarget = target;
    _m_judgmentPhase = JudgmentPhase::Follow;
    _m_judgmentFirstFrame = true;
    _m_judgmentElapsed = 0;
    _m_judgmentFromX = _m_offsetX / _m_judgmentZoom;
    _m_judgmentFromY = _m_offsetY / _m_judgmentZoom;
    _m_judgmentFromZoom = _m_judgmentZoom;
    onJoystickChanged(0.0f, 0.0f);
    if (auto* ui = GameEntity::gameUI) ui->setJoystickEnabled(false);
}

void GameMap::finishJudgmentArrow(Boo::Node2D* arrow, bool hit)
{
    if (!_m_judgmentArrow || arrow != _m_judgmentArrow) return;
    _m_judgmentArrow = nullptr;
    _m_judgmentTarget = nullptr;
    _m_judgmentElapsed = 0;
    _m_judgmentFromX = _m_offsetX / _m_judgmentZoom;
    _m_judgmentFromY = _m_offsetY / _m_judgmentZoom;
    _m_judgmentFromZoom = _m_judgmentZoom;
    if (hit) {
        _m_judgmentPhase = JudgmentPhase::Impact;
        return;
    }
    _m_judgmentPhase = JudgmentPhase::Return;
}

void GameMap::updateJudgmentCamera(float realDelta)
{
    if (!isJudgmentActive()) return;
    auto* player = GameEntity::gamePlayer;
    if (!player || GameEntity::gameState == EGameState::Result) {
        _m_judgmentPhase = JudgmentPhase::Inactive;
        _m_judgmentArrow = nullptr;
        _m_judgmentTarget = nullptr;
        _applyJudgmentView(_m_offsetX / _m_judgmentZoom, _m_offsetY / _m_judgmentZoom, 1.0f);
        if (player) setOffset(-player->getPosX(), -player->getPosY());
        return;
    }

    // 出箭帧沿用玩家镜头，下一帧再开始跟拍插值。
    if (isJudgmentStarting()) {
        _m_judgmentFirstFrame = false;
        return;
    }

    _m_judgmentElapsed += realDelta;
    if (_m_judgmentPhase == JudgmentPhase::Impact) {
        // 近距离命中时继续完成放大，缩放中心仍是命中时的镜头焦点。
        const float t = std::clamp(_m_judgmentElapsed / kJudgmentFollowTime, 0.0f, 1.0f);
        const float blend = t * t * (3.0f - 2.0f * t);
        _applyJudgmentView(_m_judgmentFromX, _m_judgmentFromY,
                           std::lerp(_m_judgmentFromZoom, kJudgmentZoom, blend));
        if (t >= 1.0f && std::none_of(_m_expBalls.begin(), _m_expBalls.end(),
                [](const EfExpBall* ball) { return ball->isEjecting(); })) {
            _m_judgmentFromZoom = _m_judgmentZoom;
            _m_judgmentPhase = JudgmentPhase::Return;
            _m_judgmentElapsed = 0;
        }
        return;
    }

    float x = 0;
    float y = 0;
    float duration = kJudgmentFollowTime;
    if (_m_judgmentPhase == JudgmentPhase::Follow) {
        x = _m_judgmentArrow->getPosition().getX();
        y = _m_judgmentArrow->getPosition().getY();
    } else if (_m_judgmentPhase == JudgmentPhase::Return) {
        x = player->getPosX();
        y = player->getPosY();
        duration = 0.36f;
    }

    const float t = std::clamp(_m_judgmentElapsed / duration, 0.0f, 1.0f);
    const float blend = t * t * (3.0f - 2.0f * t);
    x = -x;
    y = -y;
    // 跟拍/回归目标均按玩家移动时的边界临界值钳制：跟拍阶段地图放大1.4倍，可视半宽按zoom折算，
    // 锁定靠边界的怪物时地图最多移到边界贴屏幕边缘，不会移出屏幕露出边界
    if (_m_judgmentPhase == JudgmentPhase::Follow) _clampOffset(x, y, kJudgmentZoom);
    else if (_m_judgmentPhase == JudgmentPhase::Return) _clampOffset(x, y);
    const float targetZoom = _m_judgmentPhase == JudgmentPhase::Follow ? kJudgmentZoom : 1.0f;
    _applyJudgmentView(std::lerp(_m_judgmentFromX, x, blend), std::lerp(_m_judgmentFromY, y, blend),
                       std::lerp(_m_judgmentFromZoom, targetZoom, blend));

    if (_m_judgmentPhase == JudgmentPhase::Return && t >= 1.0f) {
        _m_judgmentPhase = JudgmentPhase::Inactive;
        if (auto* ui = GameEntity::gameUI) ui->setJoystickEnabled(true);
    }
}

void GameMap::setOffset(float x, float y)
{
    if (isJudgmentActive()) return;
    _clampOffset(x, y);
    _applyOffset(x, y);
}

void GameMap::_applyJudgmentView(float x, float y, float zoom)
{
    if (_m_node && zoom != _m_judgmentZoom) _m_node->setScale(zoom, zoom, 1.0f);
    _m_judgmentZoom = zoom;
    _applyOffset(x * zoom, y * zoom);
}

void GameMap::_applyOffset(float x, float y)
{
	_m_offsetX = x;
	_m_offsetY = y;
	if (_m_node) {
		_m_node->setPosition(x, y, 0.0f);
	}
}
