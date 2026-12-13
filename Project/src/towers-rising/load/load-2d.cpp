#include "load-2d.h"
#include "components/load-ui.h"
#include "load-resources.h"
#include "../towers-rising.h"
#include "../global/global-config.h"
#include "../global/global-data.h"
#include "boo.h"
#include "log.h"
#include "core/scene/node-2d.h"
#include "core/renderer/camera.h"
#include "core/asset/asset-manager.h"
#include <algorithm>
#include <set>
#include "core/renderer/ui/ui-bmfont-text.h"

Load2D::Load2D(std::string name, Boo::Node* node, std::string uuid)
    : Boo::Component(name, node, uuid) {}

void Load2D::OnAwake()
{
    // 此处只创建加载页；配置、本地数据和资源批量加载放到后续帧。
    auto* cameraNode = new Boo::Node2D("Camera2D");
    getNode()->addChild(cameraNode);
    auto* camera = dynamic_cast<Boo::Camera*>(cameraNode->addComponent("Camera"));
    camera->addGroupID(Boo::ENodeGroup::Node2D);
    camera->setProjection(Boo::ECameraProjection::Ortho);
    camera->setPriority(100);

    auto* uiNode = new Boo::Node2D("ndUI");
    uiNode->setSize(720, 1600);
    getNode()->addChild(uiNode);
    _ui = dynamic_cast<LoadUI*>(uiNode->addComponent("LoadUI"));
    _ui->showTitleLogo();
    _ui->setRetryCallback([this]() { _retry(); });

    // Boo::Node2D *ndAlpha = new Boo::Node2D("Alpha");
    // ndAlpha->setPosition(0.0f, 0.0f, 0.0f);
    // getNode()->addChild(ndAlpha);
    // // 添加alpha
    // Boo::UIBMFontText *uiAlphaText = dynamic_cast<Boo::UIBMFontText *>(ndAlpha->addComponent("UIBMFontText"));
    // if (uiAlphaText != nullptr)
    // {
    //   uiAlphaText->setMaterial("shader/ui.mtl");
    //   uiAlphaText->setBMFont("fonts/ink.fnt");
    //   uiAlphaText->setText("Alpha");
    //   uiAlphaText->setSize(70);
    // }
}

void Load2D::Update(float deltaTime)
{
    // 第一帧的delta可能包含应用启动耗时，不能用它跳过0.1秒等待。
    if (_firstFrame) { _firstFrame = false; return; }
    if (_state == State::Waiting) {
        _elapsed += deltaTime;
        if (_elapsed >= 0.1f) _startLoading();
    } else if (_state == State::Loading && !_batchPending) {
        _loadNextBatch();
    } else if (_state == State::Complete) {
        // 留一帧显示100%；不在资源回调中销毁场景。
        _elapsed += deltaTime;
        if (_elapsed >= 0.15f) {
            _state = State::Leaving;
            TowersRising::getInstance()->openHomeScene();
            return;
        }
    }
}

void Load2D::_startLoading()
{
    GlobalData::loadBuildingData();
    GlobalData::loadAudioSettings();
    // 签到/任务数据读取并检测新的一天(只依赖本地缓存，随启动统一初始化)
    GlobalData::loadSignInData();
    GlobalData::loadTaskData();
    // 建筑金币产出时间戳读取(只依赖本地缓存，默认从当前时刻开始累积)
    GlobalData::loadOutputData();
    _collectResourcePaths();
    _state = State::Loading;
    _ui->setProgress(0, int(_paths.size()));
    LOGI("[TowersRising:GlobalData]::Load2D: preload %d resources", int(_paths.size()));
}

void Load2D::_collectResourcePaths()
{
    // home/icons图集在启动时预载；动物及弹窗角色图集由playAsync按需加载。
    // 局内角色、怪物、特效由GameLoad收集，未入图集的建筑/大图继续按需加载。
    std::set<std::string> unique(std::begin(kHomeResourcePaths), std::end(kHomeResourcePaths));
    _paths.assign(unique.begin(), unique.end());
}

void Load2D::_loadNextBatch()
{
    if (_loaded == _paths.size()) {
        if (!GlobalConfig::loadConfig("configs/game-config.json") ||
            !GlobalConfig::loadLevelData("configs/level-data.json")) {
            _state = State::Failed;
            _ui->showFailure();
            return;
        }
        GlobalData::loadPlayerData();
        // 角色数据依赖配置表(角色id列表)，须在配置加载成功后初始化
        GlobalData::initRoleData();
        // 武器数据依赖Weapon表，同样在配置加载成功后初始化(读取weapon_use)
        GlobalData::initWeaponData();
        GlobalData::loadTitleData();
        LOGI("[TowersRising:Load2D]::Startup preload complete (%zu resources)", _loaded);
        _state = State::Complete;
        _elapsed = 0;
        return;
    }

    // 引擎的异步接口在主线程分帧执行；每批仅2项，避免一次处理16张图阻塞画面。
    const size_t end = std::min(_loaded + 2, _paths.size());
    const std::vector<std::string> batch(_paths.begin() + _loaded, _paths.begin() + end);
    _batchPending = true;
    _taskId = Boo::assetManager->asyncLoadAssets(batch,
        [this, batch](std::vector<Boo::Asset*> assets) {
            _batchPending = false;
            _taskId = -1;
            // bool failed = assets.size() != batch.size();
            // // 引擎返回顺序不等于提交顺序，按路径检查缓存才能准确记录失败资源。
            // for (const auto& path : batch) {
            //     if (!Boo::assetManager->getAsset(path)) {
            //         LOGE("Load2D: failed to load %s", path.c_str());
            //         failed = true;
            //     }
            // }
            // if (failed) {
            //     _state = State::Failed;
            //     _ui->showFailure();
            //     return;
            // }
            _loaded += batch.size();
            _ui->setProgress(int(_loaded), int(_paths.size()));
        });
}

void Load2D::_retry()
{
    if (_state != State::Failed) return;
    if (_paths.empty()) {
        _state = State::Waiting;
        _elapsed = 0;
    } else {
        _state = State::Loading;
    }
    _ui->setProgress(int(_loaded), int(_paths.size()));
}

void Load2D::OnDestroy()
{
    if (_taskId >= 0) Boo::assetManager->removeAsyncLoadCall(_taskId);
    _taskId = -1;
}
