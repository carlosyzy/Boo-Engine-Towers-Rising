#include "../../../global/text-colors.h"
#include "../game-mgr.h"
#include "game-ui-life-hint.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-bmfont-text.h"

// 飘字存活总时长(秒)
static const float kTotalLife = 1.0f;
// 向上飘动速度(像素/秒)
static const float kFloatSpeed = 50.0f;
// 文字大小
static const int kFontSize = 40;
// 渐隐开始比例(存活进度超过此值开始渐隐)
static const float kFadeStartRatio = 0.5f;
// 渐隐结束透明度(降到0.5即销毁，不再继续变透明)
static const float kFadeEndAlpha = 0.5f;

GameUILifeHint::GameUILifeHint(std::string name, Boo::Node* node, std::string uuid)
	: Boo::Component(name, node, uuid)
	, _m_node(nullptr)
	, _m_text(nullptr)
	, _m_lifeTimer(0.0f)
	, _m_totalLife(kTotalLife)
	, _m_floatSpeed(kFloatSpeed)
	, _m_colorR(1.0f)
	, _m_colorG(1.0f)
	, _m_colorB(1.0f)
{
}

GameUILifeHint::~GameUILifeHint() {}

void GameUILifeHint::OnAwake()
{
	_m_node = dynamic_cast<Boo::Node2D*>(getNode());
	if (!_m_node) return;

	_m_node->setAnchor(0.5f, 0.5f);

	_m_text = dynamic_cast<Boo::UIBMFontText*>(_m_node->addComponent("UIBMFontText"));
	if (_m_text) {
		// _m_text->setMaterial("shader/ui.mtl");
		_m_text->setBMFont("fonts/ink.fnt");
		_m_text->setSize(kFontSize);
		_m_text->setLineHeight(kFontSize);
	}
}

void GameUILifeHint::OnEnable() {}

// 向上飘动 + 渐隐，到时销毁
void GameUILifeHint::Update(float deltaTime)
{
	if (!GameMgr::applyBattleTime(deltaTime)) return;
	if (!_m_node) return;

	_m_lifeTimer += deltaTime;

	// 向上飘动
	float y = _m_node->getPosition().getY();
	_m_node->setPosition(_m_node->getPosition().getX(), y + _m_floatSpeed * deltaTime, 0.0f);

	// 渐隐：后半段透明度从1降到kFadeEndAlpha(0.5)后消失
	if (_m_text) {
		float ratio = _m_lifeTimer / _m_totalLife;
		if (ratio >= kFadeStartRatio) {
			float t = (ratio - kFadeStartRatio) / (1.0f - kFadeStartRatio);
			float alpha = 1.0f - t * (1.0f - kFadeEndAlpha);
			_m_text->setColor(_m_colorR, _m_colorG, _m_colorB, alpha);
		}
	}

	// 到达存活时长：销毁自身节点
	if (_m_lifeTimer >= _m_totalLife) {
		_m_node->destroy();
	}
}

void GameUILifeHint::LateUpdate(float deltaTime) {}

void GameUILifeHint::OnDisable() {}

void GameUILifeHint::OnDestroy()
{
	_m_node = nullptr;
	_m_text = nullptr;
}

// 受伤显示伤害数字，暴击附带文字；回血和闪避沿用原提示。
void GameUILifeHint::init(int value, EObjectType type, bool add, bool crit, bool dodge)
{
	if (_m_text) {
		const char* prefix = (crit && !add) ? "暴击" : "";
		_m_text->setText(dodge ? "闪避" :
			std::string(prefix) + (add ? "+" : "-") + std::to_string(value));
	}

	const bool positive = dodge || add || type == EObjectType::Monster;
	_m_colorR = positive ? TextColors::PositiveR : (type == EObjectType::Player ? 0.0f : TextColors::NegativeR);
	_m_colorG = positive ? TextColors::PositiveG : (type == EObjectType::Player ? 0.0f : TextColors::NegativeG);
	_m_colorB = positive ? TextColors::PositiveB : (type == EObjectType::Player ? 0.0f : TextColors::NegativeB);
	if (_m_text) {
		_m_text->setColor(_m_colorR, _m_colorG, _m_colorB, 1.0f);
	}
}
