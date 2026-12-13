#include "../../../global/text-colors.h"
#include "../../../core/sprite-resource.h"
#include "popup-task.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/renderer/ui/ui-bmfont-text.h"
#include "core/components/ui/ui-button.h"
#include "core/components/ui/ui-input-event-intercept.h"
#include "core/components/ui/ui-list-view/ui-list-view.h"
#include "core/components/ui/ui-list-view/ui-list-view-item.h"
#include "../../../global/global-config.h"
#include "../../../global/global-data.h"
#include "core/util/json-util.h"
#include <algorithm>
#include <utility>

// 签到与任务均读取 XLSX 导出配置；reward内的count为奖励数量。
// 奖励id约定：1=金币 2=体力 3=经验，
// type: 0-累积击杀怪物(每日任务，新的一天重置档次与击杀数)，1-累积登陆天数(累积任务)
// targets: 档次目标数组从低到高，当前档次进度来自GameData本地缓存，
//          全部档次领取完成后该任务不再出现在列表中
// reward: 领取每个档次的奖励(该任务全部档次共用)


// panel尺寸保持原设计，底板统一使用popup-panel-0.png并由bg节点适配。
static const float kPanelWidth = 664.0f;
static const float kPanelHeight = 816.0f;

PopupTask::PopupTask(std::string name, Boo::Node *node, std::string uuid)
	: Boo::Component(name, node, uuid), _m_ndMask(nullptr), _m_ndPanel(nullptr), _m_ndBg(nullptr), _m_ndContent(nullptr), _m_ndTitleBar(nullptr), _m_ndTitle(nullptr), _m_ndClose(nullptr), _m_isAnimating(false), _m_isHiding(false), _m_animTime(0.0f), _m_animDuration(0.15f), _m_animFromScale(0.5f), _m_animToScale(1.0f)
{
}

PopupTask::~PopupTask() {}

void PopupTask::OnAwake()
{
	_loadTasks();
	_createMask();
	_createPanel();
	// 不播动画，首次show时弹出
}

void PopupTask::OnEnable() {}

void PopupTask::Update(float deltaTime)
{
	_updatePanelAnim(deltaTime);
}

void PopupTask::LateUpdate(float deltaTime) {}

void PopupTask::OnDisable() {}

void PopupTask::OnDestroy()
{
}

void PopupTask::show()
{
	// 激活节点(已激活无操作)，mask直接显示
	if (_node)
	{
		_node->setActive(true);
	}
	// 重建展示任务列表(整条完成的任务不显示)，同步列表数量
	_refreshTasks();
	_refreshItems();

	// panel弹出动画：当前scale -> 1.0
	_m_isHiding = false;
	_m_isAnimating = true;
	_m_animTime = 0.0f;
	if (_m_ndPanel)
	{
		_m_animFromScale = _m_ndPanel->getScale().getX();
	}
	_m_animToScale = 1.0f;
}

void PopupTask::hide()
{
	if (_m_isHiding)
		return;
	_m_isHiding = true;
	_m_isAnimating = true;
	_m_animTime = 0.0f;
	// 从当前scale开始缩小
	if (_m_ndPanel)
	{
		_m_animFromScale = _m_ndPanel->getScale().getX();
	}
	_m_animToScale = 0.5f;
}

// =========================================================================
// 遮罩创建(统一结构：720x1280默认图+黑色半透明+点击关闭+拦截)
// =========================================================================

void PopupTask::_createMask()
{
	Boo::Node2D *node = dynamic_cast<Boo::Node2D *>(getNode());
	if (!node)
		return;

	_m_ndMask = new Boo::Node2D("Mask");
	node->addChild(_m_ndMask);
	_m_ndMask->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndMask->setSize(720.0f, 1600.0f);
	_m_ndMask->setAnchor(0.5f, 0.5f);

	// 默认图，黑色半透明
	Boo::UISprite *maskSprite = dynamic_cast<Boo::UISprite *>(_m_ndMask->addComponent("UISprite"));
	if (maskSprite)
	{
		// maskSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(maskSprite, Boo::AssetBuiltinTexture::Default);
		maskSprite->setColor(0.0f, 0.0f, 0.0f, 0.85f);
	}

	// 点击遮罩关闭(拦截参数true，阻止穿透)
	_m_ndMask->addComponent("UIButton");
	Boo::UIButton *maskBtn = dynamic_cast<Boo::UIButton *>(_m_ndMask->getComponent("UIButton"));
	maskBtn->setType(Boo::EUIButtonType::Scale);
	if (maskBtn)
	{
		maskBtn->setPressedScale(1.0f, 1.0f, 1.0f); // 全屏遮罩不做按压缩放
		maskBtn->setOnClickListener([this](Boo::FNodeTouchEvent &event)
									{
			Boo::audioManager->playSound("audios/button.mp3");
			hide(); });
	}
}

// =========================================================================
// 面板创建(含bg/标题栏/关闭按钮；内容待定)
// =========================================================================

void PopupTask::_createPanel()
{
	Boo::Node2D *node = dynamic_cast<Boo::Node2D *>(getNode());
	if (!node)
		return;

	// panel是面板本体：尺寸=底板尺寸(缩放动画以面板中心对称)
	_m_ndPanel = new Boo::Node2D("panel");
	node->addChild(_m_ndPanel);
	_m_ndPanel->setPosition(0.0f, -3.0f, 0.0f);
	_m_ndPanel->setSize(kPanelWidth, kPanelHeight);
	_m_ndPanel->setAnchor(0.5f, 0.5f);
	_m_ndPanel->setScale(0.5f, 0.5f, 0.5f); // 初始0.5，show时弹出

	// 点击面板区域不触发后面的事件
	_m_ndPanel->addComponent("UIInputEventIntercept");

	// bg：panel第一个子节点，底板(任务底板图，尺寸=图片像素)
	_m_ndBg = new Boo::Node2D("bg");
	_m_ndPanel->addChild(_m_ndBg);
	_m_ndBg->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndBg->setSize(kPanelWidth, kPanelHeight);
	_m_ndBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite *bgSprite = dynamic_cast<Boo::UISprite *>(_m_ndBg->addComponent("UISprite"));
	if (bgSprite)
	{
		// bgSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(bgSprite, "images/home/popup-panel-0.png", true);
	}

	// TitleBar：panel第二个子节点，标题栏容器(@(0,0)，子节点直接用panel局部坐标)
	_m_ndTitleBar = new Boo::Node2D("TitleBar");
	_m_ndPanel->addChild(_m_ndTitleBar);
	_m_ndTitleBar->setPosition(0.0f, 0.0f, 0.0f);
	_m_ndTitleBar->setSize(kPanelWidth, kPanelHeight);
	_m_ndTitleBar->setAnchor(0.5f, 0.5f);

	// TitleBar内bg：统一标题细线
	Boo::Node2D *titleBarBg = new Boo::Node2D("bg");
	_m_ndTitleBar->addChild(titleBarBg);
	titleBarBg->setPosition(0.0f, 280.0f, 0.0f);
	titleBarBg->setSize(556.0f, 2.0f);
	titleBarBg->setAnchor(0.5f, 0.5f);
	Boo::UISprite *titleBarSprite = dynamic_cast<Boo::UISprite *>(titleBarBg->addComponent("UISprite"));
	if (titleBarSprite)
	{
		// titleBarSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(titleBarSprite, "images/home/popup-title-line-0.png", true);
	}

	// Title：标题文字"每日任务"(fs75,#282820)
	_m_ndTitle = new Boo::Node2D("Title");
	_m_ndTitleBar->addChild(_m_ndTitle);
	_m_ndTitle->setPosition(0.0f, 310.5f, 0.0f);
	_m_ndTitle->setSize(300.0f, 100.0f);
	_m_ndTitle->setAnchor(0.5f, 0.5f);
	Boo::UIBMFontText *titleText = dynamic_cast<Boo::UIBMFontText *>(_m_ndTitle->addComponent("UIBMFontText"));
	if (titleText)
	{
		// titleText->setMaterial("shader/ui.mtl");
		titleText->setBMFont("fonts/ink.fnt");
		titleText->setSize(76);
		titleText->setLineHeight(76);
		titleText->setColor(TextColors::Normal);
		titleText->setText("每日任务");
	}

	// 列表视口位于标题线下方；保持原item的中心x和首行y。
	_m_ndContent = new Boo::Node2D("Content");
	_m_ndPanel->addChild(_m_ndContent);
	_m_ndContent->setPosition(13.0f, -40.0f, 0.0f);
	_m_ndContent->setSize(566.0f, 562.0f);
	_m_ndContent->setAnchor(0.5f, 0.5f);
	_m_listView = dynamic_cast<Boo::UIListView *>(_m_ndContent->addComponent("UIListView"));
	if (_m_listView)
	{
		_m_listView->onActivateItemCallback([this](Boo::UIListViewItem *listItem, int index)
											{
			const bool valid = index >= 0 && index < static_cast<int>(_m_viewTasks.size());
            listItem->getNode()->setActive(valid);
            if (!valid) return;
			auto* item = dynamic_cast<PopupTaskItem*>(listItem->getNode()->getComponent("PopupTaskItem"));
			if (item) {
				item->setData(_m_viewTasks[index], [this](int taskId) { _onTaskClaimed(taskId); }, index + 1);
			} });
        _m_listView->onDeactivateItemCallback([](Boo::UIListViewItem* item, int) {
            item->getNode()->setActive(false);
        });
		_m_listView->onCreateItemCallback([this]()
										  { return _createItemNode(); });
		// 展示列表在show时由_refreshTasks重建，这里先按0初始化
		_m_listView->initListView(0, 0);
	}

	// BtnClose：关闭按钮(BtnClose.png圆底红X图，中心点位于弹窗panel右上角)
	_m_ndClose = new Boo::Node2D("BtnClose");
	_m_ndPanel->addChild(_m_ndClose);
	_m_ndClose->setPosition(kPanelWidth / 2.0f - 50.0f, kPanelHeight / 2.0f - 50.0f, 0.0f);
	_m_ndClose->setSize(54.0f, 54.0f);
	_m_ndClose->setAnchor(0.5f, 0.5f);
	Boo::UISprite *closeSprite = dynamic_cast<Boo::UISprite *>(_m_ndClose->addComponent("UISprite"));
	if (closeSprite)
	{
		// closeSprite->setMaterial("shader/ui.mtl");
		SpriteResource::apply(closeSprite, "images/home/home-atlas.atlas#BtnClose.png", true);
	}
	Boo::Node2D *closeTextNode = new Boo::Node2D("Text");
	closeTextNode->setPosition(0.0f, 0.0f, 0.0f);
	closeTextNode->setSize(40.0f, 40.0f);
	closeTextNode->setAnchor(0.5f, 0.5f);
	_m_ndClose->addChild(closeTextNode);
	Boo::UIBMFontText *closeText = dynamic_cast<Boo::UIBMFontText *>(closeTextNode->addComponent("UIBMFontText"));
	if (closeText)
	{
		// closeText->setMaterial("shader/ui.mtl");
		closeText->setBMFont("fonts/ink.fnt");
		closeText->setSize(33);
		closeText->setLineHeight(33);
		closeText->setColor(TextColors::Normal);
		closeText->setText("X");
	}
	closeTextNode->setActive(false); // X已内含在关闭按钮图中
	_m_ndClose->addComponent("UIButton");
	Boo::UIButton *closeBtn = dynamic_cast<Boo::UIButton *>(_m_ndClose->getComponent("UIButton"));
	closeBtn->setType(Boo::EUIButtonType::Scale);
	if (closeBtn)
	{
		closeBtn->setOnClickListener([this](Boo::FNodeTouchEvent &event)
									 {
			Boo::audioManager->playSound("audios/button.mp3");
			hide(); });
	}
}

// 创建任务条目布局槽，PopupTaskItem继续使用原有文字、进度条和按钮样式。
Boo::Node2D *PopupTask::_createItemNode()
{
	Boo::Node2D *itemNode = new Boo::Node2D("TaskItem");
	// 74高的布局槽加上列表2px间距，保留原来的76px行距。
	itemNode->setSize(566.0f, 74.0f);
	itemNode->setAnchor(0.5f, 0.5f);

	PopupTaskItem *item = dynamic_cast<PopupTaskItem *>(itemNode->addComponent("PopupTaskItem"));
	if (item)
	{
		_m_items.push_back(item);
	}

	return itemNode;
}

void PopupTask::_loadTasks() {
    _m_tasks.clear();
    for(const auto& config:GlobalConfig::getTaskConfigs()) {
        PopupTaskItemData data;data.id=config.id;data.desc=config.name;data.type=config.type;
        data.targets=config.targets;data.reward=config.rewards;_m_tasks.push_back(data);
    }
    std::sort(_m_tasks.begin(),_m_tasks.end(),[](const auto& a,const auto& b){return a.id<b.id;});
}


// =========================================================================
// 任务展示状态刷新：每个任务类型单独函数处理，从GameData取当前档次；
// 整条任务完成的返回false不再出现在列表中
// =========================================================================

// 任务1-累积击杀怪物(每日)：当前档次=taskKillTier(已领取档次数)，
// 进度=今日击杀数，目标=当前档次targets值；5个档次全部领取即整条完成
bool PopupTask::_refreshTaskKill(PopupTaskItemData &data)
{
	const int tier = GlobalData::taskKillTier;
	if (tier < 0 || tier >= static_cast<int>(data.targets.size()))
		return false; // 全部档次已领取，任务不再显示
	data.curProgress = GlobalData::taskKillCount;
	data.targetProgress = data.targets[tier];
	return true;
}

// 任务2-累积登陆天数(累积)：当前档次=已领取天数(连续登陆多天未领时，
// 可从最小档次开始依次多次领取)，进度=累积登陆天数，目标=当前档次targets值；
// 7个档次全部领取即整条完成
bool PopupTask::_refreshTaskLogin(PopupTaskItemData &data)
{
	const int claimed = GlobalData::taskLoginClaimed;
	if (claimed < 0 || claimed >= static_cast<int>(data.targets.size()))
		return false; // 7天全部领取，任务不再显示
	data.curProgress = GlobalData::taskLoginDays;
	data.targetProgress = data.targets[claimed];
	return true;
}

// 重建展示任务列表：按任务类型分发刷新当前档次进度，
// 完成任务不包含；列表数量变化后重新init列表(条目自动复用/回收)
void PopupTask::_refreshTasks()
{
    // 列表只增加复用槽位，不会在数据减少时删除节点，先清掉旧显示。
    for (auto* item : _m_items) item->getNode()->setActive(false);
	_m_viewTasks.clear();
	for (const auto &task : _m_tasks)
	{
		PopupTaskItemData view = task;
		bool visible = false;
		switch (task.type)
		{
		case 0:
			visible = _refreshTaskKill(view);
			break;
		case 1:
			visible = _refreshTaskLogin(view);
			break;
		default:
			LOGW("[TowersRising:PopupTask]::unknown task type %d (id=%d)", task.type, task.id);
			break;
		}
		if (visible)
		{
			_m_viewTasks.push_back(view);
		}
	}
	if (_m_listView)
	{
		_m_listView->initListView(static_cast<int>(_m_viewTasks.size()), 0);
	}
}

// 刷新所有任务条目(数据+领取回调)
void PopupTask::_refreshItems()
{
	for (size_t i = 0; i < _m_items.size(); i++)
	{
		auto *listItem = dynamic_cast<Boo::UIListViewItem *>(_m_items[i]->getNode()->getComponent("UIListViewItem"));
		if (!listItem || !listItem->getIsActive())
			continue;
		const int index = listItem->getIndex();
		if (index >= 0 && index < static_cast<int>(_m_viewTasks.size()))
		{
			_m_items[i]->setData(_m_viewTasks[index], [this](int taskId)
								 { _onTaskClaimed(taskId); }, index + 1);
		}
	}
}

void PopupTask::setOnRewardsGranted(std::function<void(const std::vector<RewardItem> &)> callback)
{
	_m_onRewardsGranted = std::move(callback);
}

// =========================================================================
// 红点判断(静态方法，供HomeUI入口红点在弹窗创建前调用)：
// 任一任务的当前档次已完成且未领取即有可领取任务
// =========================================================================

// 任务1-累积击杀怪物：当前档次(已领取档次数)击杀数达标即可领取
bool PopupTask::_isKillTaskClaimable(const std::vector<int> &targets)
{
	const int tier = GlobalData::taskKillTier;
	return tier >= 0 && tier < static_cast<int>(targets.size())
		&& GlobalData::taskKillCount >= targets[tier];
}

// 任务2-累积登陆天数：当前档次(已领取天数)登陆天数达标即可领取
bool PopupTask::_isLoginTaskClaimable(const std::vector<int> &targets)
{
	const int claimed = GlobalData::taskLoginClaimed;
	return claimed >= 0 && claimed < static_cast<int>(targets.size())
		&& GlobalData::taskLoginDays >= targets[claimed];
}

// 是否存在可领取的任务：按任务类型分发单独函数判断
bool PopupTask::isTaskClaimable() {
    for(const auto& config:GlobalConfig::getTaskConfigs()) {
        if(config.type==0 && _isKillTaskClaimable(config.targets)) return true;
        if(config.type==1 && _isLoginTaskClaimable(config.targets)) return true;
    }
    return false;
}


// 领取入口再次校验，防止重复领取或未完成任务发奖：
// 每个任务类型单独函数校验并推进档次，成功后统一发奖并重建列表
// (领取后进入下一档次继续显示；整条领取完成的任务从列表移除)
void PopupTask::_onTaskClaimed(int taskId) {
    const auto rewards=GlobalData::claimTask(taskId);
    _refreshTasks();
    if(rewards.empty()) return;
    if(_m_onRewardsGranted) _m_onRewardsGranted(rewards); // 已入账，仅展示。
}


// 任务1领取：校验今日击杀数达到当前档次(与红点共用条件)，档次+1写回缓存



// 任务2领取：校验累积登陆天数达到当前档次(与红点共用条件)，已领取天数+1写回缓存



// =========================================================================
// panel动画：show 当前->1.0，hide 当前->0.5(结束后隐藏节点)
// =========================================================================

void PopupTask::_updatePanelAnim(float deltaTime)
{
	if (!_m_isAnimating || !_m_ndPanel)
		return;

	_m_animTime += deltaTime;
	_m_animDuration = _m_isHiding ? 0.15f : 0.40f;
	float t = _m_animTime / _m_animDuration;
	if (t < 0.0f)
		t = 0.0f;
	if (t >= 1.0f)
	{
		t = 1.0f;
		_m_isAnimating = false;
	}

	const auto smoothStep = [](float value)
	{
		return value * value * (3.0f - 2.0f * value);
	};
	float scale;
	if (_m_isHiding)
	{
		scale = _m_animFromScale + (_m_animToScale - _m_animFromScale) * smoothStep(t);
	}
	else if (t < 0.48f)
	{
		// 先放大到最终大小的106%。
		scale = _m_animFromScale + (_m_animToScale * 1.06f - _m_animFromScale) * smoothStep(t / 0.48f);
	}
	else if (t < 0.76f)
	{
		// 轻微回缩到98%。
		scale = _m_animToScale * (1.06f - 0.08f * smoothStep((t - 0.48f) / 0.28f));
	}
	else
	{
		// 回到最终大小。
		scale = _m_animToScale * (0.98f + 0.02f * smoothStep((t - 0.76f) / 0.24f));
	}
	_m_ndPanel->setScale(scale, scale, scale);

	// 关闭动画结束，隐藏节点(不销毁，下次show直接复用)
	if (t >= 1.0f && _m_isHiding)
	{
		_m_isHiding = false;
		if (_node)
		{
			_node->setActive(false);
		}
	}
}
