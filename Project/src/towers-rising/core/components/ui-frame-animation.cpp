#include "ui-frame-animation.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include "core/asset/atlas-asset.h"
#include "core/asset/texture-asset.h"
#include "boo.h"
#include "log.h"
#include <set>

UIFrameAnimation::UIFrameAnimation(std::string name, Boo::Node* node, std::string uuid)
    : Boo::Component(name, node, uuid)
    , _m_interval(0.1f)
    , _m_elapsed(0.0f)
    , _m_curIndex(0)
    , _m_playing(false)
    , _m_loop(false)
{
    _layer = Boo::EComponentLayer::Layer2D;
}

UIFrameAnimation::~UIFrameAnimation() {}
void UIFrameAnimation::OnAwake() {}
void UIFrameAnimation::OnEnable() {}
void UIFrameAnimation::LateUpdate(float deltaTime) {}
void UIFrameAnimation::OnDisable() {}

void UIFrameAnimation::Update(float deltaTime)
{
    if (!_m_playing || (_playbackBlocked && _playbackBlocked())) return;
    _m_elapsed += deltaTime * _m_playbackSpeed;
    if (_m_elapsed < _m_interval) return;
    _m_elapsed -= _m_interval;
    ++_m_curIndex;

    if (_onMidCallback && !_m_loop && _m_curIndex == int(_m_frames.size() / 2)) {
        const auto generation = _m_requestGeneration;
        auto callback = _onMidCallback;
        _onMidCallback = nullptr;
        callback();
        // 回调可能开始新的动画；本次Update不再推进旧动画。
        if (generation != _m_requestGeneration) return;
    }
    if (_m_curIndex >= int(_m_frames.size())) {
        if (_m_loop) {
            _m_curIndex = 0;
        } else {
            _m_playing = false;
            if (_node) _node->destroy();
            return;
        }
    }
    _applyCurrentFrame();
}

void UIFrameAnimation::_cancelAsyncLoad()
{
    ++_m_requestGeneration;
    if (_m_asyncLoadId >= 0) {
        Boo::assetManager->removeAsyncLoadCall(_m_asyncLoadId);
        _m_asyncLoadId = -1;
    }
}

void UIFrameAnimation::OnDestroy()
{
    _cancelAsyncLoad();
    _m_playing = false;
    _m_atlas = nullptr;
}

void UIFrameAnimation::setMidCallback(std::function<void()> callback)
{
    _onMidCallback = callback;
}

void UIFrameAnimation::_applyCurrentFrame()
{
    auto* sprite = dynamic_cast<Boo::UISprite*>(_node ? _node->getComponent("UISprite") : nullptr);
    if (!sprite) return;
    if (_m_atlas) sprite->setAtlasFrame(_m_atlas, _m_frames[_m_curIndex]);
    else sprite->setTexture(_m_frames[_m_curIndex]);
}

void UIFrameAnimation::_startPlayback(float interval, Boo::AtlasAsset* atlas,
    const std::vector<std::string>& frames, bool loop)
{
    _cancelAsyncLoad();
    _m_playing = false;
    _m_atlas = nullptr;
    _m_frames.clear();
    if (frames.empty()) {
        LOGE("[TowersRising:UIFrameAnimation]::frames is empty");
        return;
    }
    auto* sprite = dynamic_cast<Boo::UISprite*>(_node ? _node->getComponent("UISprite") : nullptr);
    if (!sprite) {
        LOGE("[TowersRising:UIFrameAnimation]::node has no UISprite component");
        return;
    }
    if (atlas) {
        if (!atlas->getTextureAsset()) {
            LOGE("[TowersRising:UIFrameAnimation]::atlas texture is unavailable");
            return;
        }
        for (const auto& name : frames) {
            const auto& frame = atlas->getAtlasFrame(name);
            if (frame.sourceWidth <= 0 || frame.sourceHeight <= 0) {
                LOGE("[TowersRising:UIFrameAnimation]::atlas frame not found: %s", name.c_str());
                return;
            }
        }
    }
    _m_atlas = atlas;
    _m_frames = frames;
    _m_interval = interval;
    _m_curIndex = 0;
    _m_elapsed = 0.0f;
    _m_loop = loop;
    _applyCurrentFrame();
    sprite->setEnabled(true);
    _m_playing = true;
}

void UIFrameAnimation::play(float interval, const std::vector<std::string>& frames, bool loop)
{
    _startPlayback(interval, nullptr, frames, loop);
}

void UIFrameAnimation::play(float interval, Boo::AtlasAsset* atlas,
    const std::vector<std::string>& frames, bool loop)
{
    if (!atlas) {
        _cancelAsyncLoad();
        _m_playing = false;
        _m_frames.clear();
        _m_atlas = nullptr;
        LOGE("[TowersRising:UIFrameAnimation]::atlas is null");
        return;
    }
    _startPlayback(interval, atlas, frames, loop);
}

bool UIFrameAnimation::_beginAsync(const std::vector<std::string>& frames)
{
    _cancelAsyncLoad();
    _m_playing = false;
    _m_atlas = nullptr;
    _m_frames.clear();
    if (frames.empty()) {
        LOGE("[TowersRising:UIFrameAnimation]::frames is empty");
        return false;
    }
    auto* sprite = dynamic_cast<Boo::UISprite*>(_node ? _node->getComponent("UISprite") : nullptr);
    if (!sprite) return false;
    sprite->setEnabled(false);
    return true;
}

void UIFrameAnimation::playAsync(float interval, const std::vector<std::string>& frames, bool loop)
{
    if (!_beginAsync(frames)) return;
    const auto generation = _m_requestGeneration;
    const std::set<std::string> unique(frames.begin(), frames.end());
    const std::vector<std::string> paths(unique.begin(), unique.end());
    _m_asyncLoadId = Boo::assetManager->asyncLoadAssets(paths,
        [this, interval, frames, loop, generation](std::vector<Boo::Asset*>) {
            if (generation != _m_requestGeneration) return;
            _m_asyncLoadId = -1;
            for (const auto& path : frames) {
                if (!dynamic_cast<Boo::TextureAsset*>(Boo::assetManager->getAsset(path))) {
                    LOGE("[TowersRising:UIFrameAnimation]::failed to load texture %s", path.c_str());
                    return;
                }
            }
            play(interval, frames, loop);
        });
}

void UIFrameAnimation::playAsync(float interval, const std::string& atlasPath,
    const std::vector<std::string>& frames, bool loop)
{
    if (!_beginAsync(frames)) return;
    if (atlasPath.empty()) {
        LOGE("[TowersRising:UIFrameAnimation]::atlas path is empty");
        return;
    }
    const auto generation = _m_requestGeneration;
    _m_asyncLoadId = Boo::assetManager->asyncLoadAsset(atlasPath,
        [this, interval, frames, loop, generation](Boo::Asset* asset) {
            if (generation != _m_requestGeneration) return;
            _m_asyncLoadId = -1;
            auto* atlas = dynamic_cast<Boo::AtlasAsset*>(asset);
            if (!atlas || !atlas->getTextureAsset()) {
                LOGE("[TowersRising:UIFrameAnimation]::failed to load atlas");
                return;
            }
            play(interval, atlas, frames, loop);
        });
}
