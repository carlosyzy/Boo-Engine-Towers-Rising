#include "../game-map.h"
#include "../game-mgr.h"
#include "game-player-skill.h"
#include "game-player.h"
#include "../../../core/sprite-resource.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"

#include "../../../core/components/ui-frame-animation.h"
#include "../../../global/global-config.h"
#include "../base/game-actor.h"
#include "../monster/game-monster.h"
#include "../../game-entity.h"
#include <cmath>
#include <algorithm>
#include <limits>
#include <random>

// 箭技能默认参数(配置表中未提供的兜底值)
static const float kArrowMaxFlyDist = 700.0f; // 距攻击者距离上限
static const float kArrowHitRange = 25.0f;	  // 命中判定距离

GamePlayerSkill::GamePlayerSkill(std::string name, Boo::Node *node, std::string uuid)
	: Boo::Component(name, node, uuid), _m_node(nullptr), _m_attacker(nullptr), _m_target(nullptr), _m_inited(false), _m_childNode(nullptr), _m_childFrameAnim(nullptr), _m_trailNode(nullptr), _m_trail(nullptr), _m_speed(0.0f), _m_maxFlyDist(kArrowMaxFlyDist), _m_hitRange(kArrowHitRange), _m_damage(1), _m_type(EPlayerAttackSource::Main), _m_startX(0.0f), _m_startY(0.0f), _m_progress(0.0f), _m_launched(false), _m_straight(false), _m_hasDirOverride(false), _m_ovDirX(0.0f), _m_ovDirY(0.0f), _m_pierce(false), _m_pierceMaxDist(0.0f), _m_dirX(0.0f), _m_dirY(0.0f)
{
	_layer = Boo::EComponentLayer::Layer2D;
}

GamePlayerSkill::~GamePlayerSkill() {}

void GamePlayerSkill::OnAwake()
{
	_m_node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!_m_node)
		return;
	_m_node->setSize(15.0f, 15.0f);
	/*Boo::UISprite *sprite1 = dynamic_cast<Boo::UISprite *>(_m_node->addComponent("UISprite"));
	if (sprite1)
	{
		// sprite1->setMaterial("shader/ui.mtl");
		sprite1->setTexture(Boo::AssetBuiltinTexture::Default);
	}*/


	// 创建显示子节点：贴图/尺寸由init按技能配置设置
	_m_childNode = new Boo::Node2D("Sprite");
	_m_childNode->setPosition(0.0f, 0.0f, 0.0f);
	_m_childNode->setAnchor(0.5f, 0.5f);

	_m_node->addChild(_m_childNode);

	Boo::UISprite *sprite = dynamic_cast<Boo::UISprite *>(_m_childNode->addComponent("UISprite"));
	if (sprite)
	{
		sprite->setSizeMode(Boo::ESizeMode::Custom);
	}

	// 序列帧模式才挂帧动画组件(is_frame=1)
	_m_childFrameAnim = dynamic_cast<UIFrameAnimation *>(_m_childNode->addComponent("BattleFrameAnimation"));

	// 箭直线飞行，拖尾使用箭的局部坐标，随地图滚动保持对齐。
	_m_trailNode = new Boo::Node2D("Trail");
	_m_trailNode->setAnchor(0.5f, 0.5f);
	_m_trailNode->setAngle(180.0f);
	_m_trailNode->setSize(0.0f, 20.0f);
	_m_node->addChild(_m_trailNode);

	_m_trail = dynamic_cast<Boo::UISprite *>(_m_trailNode->addComponent("UISprite"));
	if (_m_trail)
	{
		_m_trail->setSizeMode(Boo::ESizeMode::Custom);
		_m_trail->setTexture("images/game/trail-white.png");
	}
}

void GamePlayerSkill::OnEnable() {}

void GamePlayerSkill::Update(float deltaTime)
{
    if (!GameMgr::applyBattleTime(deltaTime)) return;
    if (!_m_inited || !_m_node) return;
    if (GameEntity::gameState == EGameState::Result) {
        _destroy();
        return;
    }

    if (_m_postHitDistance > 0.0f &&
        (GameEntity::canSimulateCombat() || GameEntity::gameState == EGameState::WaveClear)) {
        const float step = std::min(_m_postHitDistance, _m_speed * std::max(0.0f, deltaTime));
        const auto pos = _m_node->getPosition();
        _m_node->setPosition(pos.getX() + _m_dirX * step, pos.getY() + _m_dirY * step, 0.0f);
        _m_postHitDistance -= step;
        if (_m_postHitDistance <= 0.0f) _destroy();
        return;
    }

    if (GameEntity::gameState == EGameState::WaveClear) {
        _destroy();
        return;
    }
    if (!GameEntity::canSimulateCombat()) return;

	_updateStraight(deltaTime);
}

void GamePlayerSkill::LateUpdate(float deltaTime) {}

void GamePlayerSkill::OnDisable() {}

void GamePlayerSkill::OnDestroy()
{
    if (auto* map = GameEntity::gameMap) map->finishJudgmentArrow(_m_node, false);
	_m_node = nullptr;
	_m_childNode = nullptr;
	_m_childFrameAnim = nullptr;
	_m_trailNode = nullptr;
	_m_trail = nullptr;
	_m_attacker = nullptr;
	_m_target = nullptr;
	_m_inited = false;
	_m_startX = 0.0f;
	_m_startY = 0.0f;
	_m_progress = 0.0f;
	_m_launched = false;
	_m_trailTailX = -30.0f;
	_m_trailDelayFrames = 2;
	_m_straight = false;
	_m_hasDirOverride = false;
	_m_ovDirX = 0.0f;
	_m_ovDirY = 0.0f;
	_m_pierce = false;
	_m_pierceMaxDist = 0.0f;
	_m_dirX = 0.0f;
	_m_dirY = 0.0f;
	_m_hitMonsters.clear();
}

// 初始化技能箭：按武器内嵌技能配置(速度/贴图/尺寸，sizeScale缩放)，
// 伤害取攻击者当前攻击力(damageOverride>=0时用覆盖值，如分裂小箭)；
// type标记主/附属(主攻击命中触发属性，附属如分裂小箭不触发)
void GamePlayerSkill::init(const SkillConfig *config, GameActor *attacker, GameMonster *target,
                           int damageOverride, float sizeScale, EPlayerAttackSource type)
{
	_m_attacker = attacker;
    const auto* player = dynamic_cast<GamePlayer*>(attacker);
    _m_extraBuffId = player ? player->getAttackWeaponBuff() : 0;
	_m_target = target;
	_m_type = type;

	// 拖尾颜色：按攻击者绑定属性取色(
	// 未绑定属性为默认黑色)
	const int buffId = attacker ? attacker->getBuffId() : kBuffIdNone;
	float r = 0.1f, g = 0.1f, b = 0.1f;
	if (attacker)
	{
		if (buffId == kBuffIdBurn)
		{
			r = 240.0f / 255.0f;
			g = 68.0f / 255.0f;
			b = 44.0f / 255.0f;
		}
		else if (buffId == kBuffIdLightning)
		{
			// ef-buff-3002/original/image.png
			r = 0x22 / 255.0f;
			g = 0xD4 / 255.0f;
			b = 0xFD / 255.0f;
		}
		else if (buffId == kBuffIdCrit)
		{
			r = 1.0f;
			g = 0xC8 / 255.0f;
			b = 0x3D / 255.0f;
		}
		else if (buffId == kBuffIdLeech)
		{
			r = 1.0f;
			g = 0.15f;
			b = 0.15f;
		}
		else if (buffId == kBuffIdWind)
		{
			r = 0x38 / 255.0f;
			g = 0xC8 / 255.0f;
			b = 0xD8 / 255.0f;
		}
		else
		{
			getAttrEffectColor(buffId, r, g, b);
		}
		if (_m_trail) _m_trail->setColor(r, g, b, 1.0f);
	}

	// 技能配置：飞行速度与显示资源(is_frame区分单图/序列帧)
	if (config)
	{
		_m_speed = (float)config->moveSpeed;
		if (_m_childNode)
		{
			// 尺寸：技能节点与显示子节点一致(分裂小箭按sizeScale缩小)
			float w = config->width * sizeScale;
			float h = config->height * sizeScale;
			if (w > 0 && h > 0)
			{
				_m_childNode->setSize(w, h);
				// _m_childNode->setPosition(config->width*0.5f , 0.0f, 0.0f);
				_m_trailTailX = -w * 0.5f;
			}

			if (config->isFrame == 0)
			{
				// 非序列帧：frame_res为图片路径
				Boo::UISprite *sprite = dynamic_cast<Boo::UISprite *>(_m_childNode->getComponent("UISprite"));
				if (sprite && !config->frameRes.empty())
				{
					// sprite->setMaterial("shader/ui.mtl");
					SpriteResource::apply(sprite, config->frameRes);
				}
			}
			else
			{
				// 序列帧：frame_res为目录 + frame_num帧数量，帧间隔从配置读取(兜底0.1s)，循环播放
				if (_m_childFrameAnim && config->frameNum > 0 && !config->frameRes.empty())
				{
					std::vector<std::string> frames;
					for (int i = 0; i < config->frameNum; i++)
					{
						frames.push_back(config->frameRes + "/" + std::to_string(i) + ".png");
					}
					float interval = config->frameInterval > 0.0f ? config->frameInterval : 0.1f;
					_m_childFrameAnim->play(interval, frames, true);
				}
			}

			if ((buffId == kBuffIdBurn || buffId == kBuffIdSlow ||
			     buffId == kBuffIdLightning || buffId == kBuffIdCrit ||
			     buffId == kBuffIdLeech || buffId == kBuffIdPurify || buffId == kBuffIdWind) && w > 0 && h > 0)
			{
				const std::string effect = "ef-buff-" + std::to_string(buffId);
				const std::string overlayRef = "images/effect/" + effect + "/" + effect + "-atlas.atlas#arrow-overlay.png";
				float visibleWidth = w, visibleHeight = h;
				float centerX = 0.0f, centerY = 0.0f;
				if (config->isFrame == 0 && config->frameRes.find('#') != std::string::npos)
				{
					if (auto* atlas = SpriteResource::atlas(config->frameRes))
					{
						const auto& frame = atlas->getAtlasFrame(SpriteResource::frameName(config->frameRes));
						if (frame.sourceWidth > 0 && frame.sourceHeight > 0 &&
							frame.sourceColorWidth > 0 && frame.sourceColorHeight > 0)
						{
							const float pixelX = w / frame.sourceWidth;
							const float pixelY = h / frame.sourceHeight;
							visibleWidth = frame.sourceColorWidth * pixelX;
							visibleHeight = frame.sourceColorHeight * pixelY;
							centerX = (frame.sourceColorX + frame.sourceColorWidth * 0.5f) * pixelX - w * 0.5f;
							centerY = h * 0.5f - (frame.sourceColorY + frame.sourceColorHeight * 0.5f) * pixelY;
						}
					}
				}
				auto* overlayNode = new Boo::Node2D("ArrowBuffOverlay");
				_m_childNode->addChild(overlayNode);
				overlayNode->setAnchor(0.5f, 0.5f);
				// Give the outer glow room beyond the arrow's visible bounds, in design units.
				float overlayWidth = visibleWidth + 4.0f * sizeScale;
				float overlayHeight = visibleHeight + 4.0f * sizeScale;
				if (auto* atlas = SpriteResource::atlas(overlayRef))
				{
					const auto& frame = atlas->getAtlasFrame(SpriteResource::frameName(overlayRef));
					if (frame.sourceWidth > 0 && frame.sourceHeight > 0 &&
						frame.sourceColorWidth > 0 && frame.sourceColorHeight > 0)
					{
						const float pixelX = overlayWidth / frame.sourceColorWidth;
						const float pixelY = overlayHeight / frame.sourceColorHeight;
						overlayWidth = frame.sourceWidth * pixelX;
						overlayHeight = frame.sourceHeight * pixelY;
						centerX += overlayWidth * 0.5f - (frame.sourceColorX + frame.sourceColorWidth * 0.5f) * pixelX;
						centerY -= overlayHeight * 0.5f - (frame.sourceColorY + frame.sourceColorHeight * 0.5f) * pixelY;
					}
				}
				overlayNode->setSize(overlayWidth, overlayHeight);
				overlayNode->setPosition(centerX, centerY, 0.0f);
				auto* overlay = dynamic_cast<Boo::UISprite *>(overlayNode->addComponent("UISprite"));
				if (overlay)
				{
					overlay->setSizeMode(Boo::ESizeMode::Custom);
					SpriteResource::apply(overlay, overlayRef);
					overlay->setColor(1.0f, 1.0f, 1.0f, 0.85f);
				}
			}

			// 箭头(图片最右侧)对齐父节点中心：子节点整体左移"宽度的一半"
			// float w = _m_childNode->getSize().getWidth();
		}
	}
	else
	{
		LOGE("[TowersRising:GamePlayerSkill]::init - Skill config is null");
	}

	// 伤害：优先覆盖值(分裂小箭)，否则取攻击者当前攻击力
	if (_m_attacker)
	{
		_m_damage = damageOverride >= 0 ? damageOverride : _m_attacker->getAttack();
	}

	// 初始位置由GameMap在创建节点时设置(如武器中心点)，此处不做处理
	_m_inited = true;
}

// 启用穿透模式(穿透技能主箭)：直线飞行，命中经过的怪物不销毁
void GamePlayerSkill::setPierce(float maxDist)
{
	_m_pierce = true;
	_m_pierceMaxDist = maxDist;
}

// 启用直线飞行模式(主攻击箭/双发副箭)：攻击瞬间锁定朝向(指定方向优先)，
// 之后不追踪；命中路线上第一只怪物即结算并销毁
void GamePlayerSkill::setStraight(bool straight, float dirX, float dirY)
{
	_m_straight = straight;
	if (straight && dirX == 0.0f && dirY == 0.0f && _m_target && _m_node) {
		Boo::Node2D* targetNode = _m_target->getNode2D();
		if (targetNode) {
			dirX = targetNode->getPosition().getX() - _m_node->getPosition().getX();
			dirY = targetNode->getPosition().getY() - _m_node->getPosition().getY();
		}
	}
	if (dirX != 0.0f || dirY != 0.0f)
	{
		float len = std::sqrt(dirX * dirX + dirY * dirY);
		if (len > 0.0001f)
		{
			_m_hasDirOverride = true;
			_m_ovDirX = dirX / len;
			_m_ovDirY = dirY / len;
			// Apply the launch angle before the new arrow can be rendered.
			if (straight && _m_node) {
				_m_node->setAngle(std::atan2(_m_ovDirY, _m_ovDirX) * (180.0f / 3.14159265358979323846f));
			}
		}
	}
}

float GamePlayerSkill::_remainingStraightDistance(float x, float y, float dirX, float dirY, float flown) const
{
    if (!_m_pierce) return _m_maxFlyDist - flown;
    if (std::fabs(x) > _m_pierceMaxDist || std::fabs(y) > _m_pierceMaxDist) return -1.0f;

    float remaining = std::numeric_limits<float>::max();
    if (dirX > 0) remaining = std::min(remaining, (_m_pierceMaxDist - x) / dirX);
    if (dirX < 0) remaining = std::min(remaining, (-_m_pierceMaxDist - x) / dirX);
    if (dirY > 0) remaining = std::min(remaining, (_m_pierceMaxDist - y) / dirY);
    if (dirY < 0) remaining = std::min(remaining, (-_m_pierceMaxDist - y) / dirY);
    return remaining;
}

void GamePlayerSkill::tryJudgment()
{
    auto* map = GameEntity::gameMap;
    const auto& monsters = GameEntity::gameMonsters;
    if (!map || map->isJudgmentActive() || !map->isWaveSpawnFinished() ||
        monsters.size() != 1 || monsters.front() != _m_target ||
        !_m_node || !_m_hasDirOverride || _m_speed <= 0 ||
        !_m_target || !_m_target->isAlive()) return;

    auto* node = _m_target->getNode2D();
    const auto* player = dynamic_cast<GamePlayer*>(_m_attacker);
    if (!node || !player) return;
    const auto targetPosition = node->getPosition();
    const float playerDx = targetPosition.getX() - player->getPosX();
    const float playerDy = targetPosition.getY() - player->getPosY();
    const float minDistance = player->getAttackRange() * 0.5f;
    if (playerDx * playerDx + playerDy * playerDy < minDistance * minDistance) return;

    const float x = _m_node->getPosition().getX();
    const float y = _m_node->getPosition().getY();
    const float remaining = _remainingStraightDistance(x, y, _m_ovDirX, _m_ovDirY, 0);
    if (remaining < 0) return;

    const float mx = targetPosition.getX() - x;
    const float my = targetPosition.getY() - y;
    const float along = std::clamp(mx * _m_ovDirX + my * _m_ovDirY, 0.0f, remaining);
    const float dx = mx - _m_ovDirX * along;
    const float dy = my - _m_ovDirY * along;
    const float radius = _m_hitRange + 0.5f * std::max(node->getSize().getWidth(), node->getSize().getHeight());
    if (dx * dx + dy * dy > radius * radius) return;

    // 发射时只掷一次暴击，命中时沿用同一结果。
    static std::mt19937 random(std::random_device{}());
    _m_launchCrit = std::bernoulli_distribution(0.60)(random) ? HitCrit::Critical : HitCrit::Normal;
    const int criticalDamage = static_cast<int>(_m_damage * GlobalConfig::rule("crit_multiplier"));
    if (_m_launchCrit == HitCrit::Critical && criticalDamage >= _m_target->getHp()) {
        _m_launchCrit = HitCrit::Judgment;
        map->beginJudgment(_m_node, _m_target);
    }
}

// 直线飞行模式帧更新(主箭/双发副箭/穿透主箭)：
// 首帧锁定发射点与飞行方向(外部指定方向优先，否则朝目标当前位置)，之后不追踪；
// 对路线经过的存活怪物结算伤害(判定半径=命中距离+怪物半尺寸)：
// 普通直线箭只结算第一次命中并延迟销毁，穿透箭每只只结算一次；
// 普通箭按发射距离、穿透箭按地图固定边界裁剪；本帧只检测边界内的路径。
void GamePlayerSkill::_updateStraight(float deltaTime)
{
    auto* map = GameEntity::gameMap;
    if (_m_launchCrit == HitCrit::Judgment && map && map->isJudgmentStarting()) return;

	// 首帧锁定发射点与飞行方向
	if (!_m_launched)
	{
		_m_startX = _m_node->getPosition().getX();
		_m_startY = _m_node->getPosition().getY();
		if (_m_hasDirOverride)
		{
			// 外部指定方向(双发副箭与主箭平行同向)
			_m_dirX = _m_ovDirX;
			_m_dirY = _m_ovDirY;
		}
		else
		{
			// 朝目标当前位置锁定(之后不追踪)
			Boo::Node2D *tNode = _m_target ? _m_target->getNode2D() : nullptr;
			if (!tNode)
			{
				_destroy();
				return;
			}
			float dx = tNode->getPosition().getX() - _m_startX;
			float dy = tNode->getPosition().getY() - _m_startY;
			float len = std::sqrt(dx * dx + dy * dy);
			if (len <= 0.0001f)
			{
				_destroy();
				return;
			}
			_m_dirX = dx / len;
			_m_dirY = dy / len;
		}
		// 图像默认朝右，按引擎顺时针角度约定计算(与武器朝向公式一致)
		_m_node->setAngle(std::atan2(_m_dirY, _m_dirX) * (180.0f / 3.14159265358979323846f));
		_m_launched = true;
	}

	// 限制本帧移动到最大飞行边界，防止越界后仍击中怪物。
	const float px = _m_node->getPosition().getX();
	const float py = _m_node->getPosition().getY();
	const float flown = std::hypot(px - _m_startX, py - _m_startY);
    const float remaining = _remainingStraightDistance(px, py, _m_dirX, _m_dirY, flown);
    if (_m_pierce && remaining < 0.0f) {
        _destroy();
        return;
    }
	const float step = std::max(0.0f, std::min(_m_speed * std::max(0.0f, deltaTime), remaining));
	const float nx = px + _m_dirX * step;
	const float ny = py + _m_dirY * step;
	_m_node->setPosition(nx, ny, 0.0f);

	// 命中判定：快照遍历(beAttack可能触发怪物死亡流程)，每只只结算一次
	std::vector<GameMonster *> monsters = GameEntity::gameMonsters;
	std::vector<std::pair<float, GameMonster*>> hits;
	for (GameMonster *monster : monsters)
	{
		if (!monster || !monster->isAlive()) continue;
		if (_m_hitMonsters.count(monster)) continue;
		Boo::Node2D *mn = monster->getNode2D();
		if (!mn) continue;
		float radius = _m_hitRange + 0.5f * std::max(mn->getSize().getWidth(), mn->getSize().getHeight());
		// 检查整段本帧飞行路径，避免高速箭跨过目标漏判。
		const float mx = mn->getPosition().getX() - px;
		const float my = mn->getPosition().getY() - py;
		const float along = std::max(0.0f, std::min(step, mx * _m_dirX + my * _m_dirY));
		float dx = mx - _m_dirX * along;
		float dy = my - _m_dirY * along;
		if (dx * dx + dy * dy <= radius * radius)
		{
			const float perpendicularSq = std::max(0.0f, mx * mx + my * my -
				(mx * _m_dirX + my * _m_dirY) * (mx * _m_dirX + my * _m_dirY));
			const float entry = mx * _m_dirX + my * _m_dirY -
				std::sqrt(std::max(0.0f, radius * radius - perpendicularSq));
			hits.push_back({std::max(0.0f, entry), monster});
		}
	}
	// 按路径进入碰撞圈的先后结算，保证普通箭命中沿途第一只怪物。
	std::stable_sort(hits.begin(), hits.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
	for (const auto& hit : hits) {
		GameMonster* monster = hit.second;
		if (!monster->isAlive()) continue;
            const HitCrit crit = monster == _m_target ? _m_launchCrit : HitCrit::Roll;
            if (map && map->isJudgmentTarget(monster) && crit != HitCrit::Judgment) continue;
            _m_hitMonsters.insert(monster);
            // 以受击前的位置为中心，即使命中致死也会产生风波。
            const auto impact = monster->getNode2D()->getPosition();
            monster->beAttack(_m_damage, _m_attacker, true, crit, _m_extraBuffId);
            if (map && crit == HitCrit::Judgment) {
                map->finishJudgmentArrow(_m_node, !monster->isAlive());
            }
            if (_m_windWaveArmed) {
                _m_windWaveArmed = false;
                if (map) {
                    map->triggerWindWave(impact.getX(), impact.getY(), _m_dirX, _m_dirY);
                }
            }
            // 非穿透箭已结算命中，后续只飞完剩余的视觉距离。
            if (!_m_pierce) {
                const float forward = (impact.getX() - nx) * _m_dirX + (impact.getY() - ny) * _m_dirY;
                if (forward > 0.0f && _m_speed > 0.0f) {
                    _m_postHitDistance = std::hypot(impact.getX() - nx, impact.getY() - ny);
                } else {
                    _destroy();
                }
                return;
            }
	}

	if (step >= remaining - 0.001f) {
		_destroy();
		return;
	}

	if (_m_trail && step > 0.0f) {
		if (_m_trailDelayFrames > 0) {
			--_m_trailDelayFrames;
		} else {
			const float length = std::min(_m_trailNode->getSize().getWidth() + step, _m_speed * 0.2f);
			_m_trailNode->setSize(length, 20.0f);
			_m_trailNode->setPosition(_m_trailTailX - length * 0.5f, 0.0f, 0.0f);
		}
	}
}

void GamePlayerSkill::_destroy()
{
	if (!_m_inited)
		return;
	_m_inited = false;
    if (auto* map = GameEntity::gameMap) map->finishJudgmentArrow(_m_node, false);
	if (_m_node)
	{
		_m_node->destroy();
	}
}

bool GamePlayerSkill::_targetAlive()
{
	// 通过怪物死亡状态位判断(怪物死亡后延迟销毁，窗口内状态可安全读取)
	return _m_target && _m_target->isAlive();
}
