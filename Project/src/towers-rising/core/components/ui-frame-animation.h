#ifndef UI_FRAME_ANIMATION_H
#define UI_FRAME_ANIMATION_H

#include "core/component/component.h"
#include "core/component/component-register.h"
#include <functional>
#include <string>
#include <vector>

namespace Boo {
    class Node;
    class Node2D;
    class AtlasAsset;
}

/**
 * @brief 帧动画组件(项目公共组件)
 * 节点必须先添加UISprite组件，保留调用方设置的显示尺寸与sizeMode
 * 按间隔依次切换图片，播放完最后一张后销毁节点
 */
class UIFrameAnimation : public Boo::Component {
public:
    UIFrameAnimation(std::string name, Boo::Node* node, std::string uuid = "");
    ~UIFrameAnimation() override;

    void OnAwake() override;
    void OnEnable() override;
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override;
    void OnDisable() override;
    void OnDestroy() override;

    /**
     * @brief 播放帧动画
     * @param interval 每张图片播放的间隔(秒)
     * @param frames 散图加载路径数组(按播放顺序)
     * @param loop 是否循环播放：true循环播放不销毁节点(不触发中间回调)，
     *             false播放完最后一张后销毁节点(默认)
     */
    void play(float interval, const std::vector<std::string>& frames, bool loop = false);

    /**
     * @brief 异步播放散图：全部图片加载成功后才显示并激活动画
     *        (用于非预加载场景，如弹窗内角色展示，避免同步IO卡顿)
     */
    void playAsync(float interval, const std::vector<std::string>& frames, bool loop = false);

    // 图集播放：atlas由调用方提供，frames只包含图集中的帧名，不是加载路径。
    void play(float interval, Boo::AtlasAsset *atlas, const std::vector<std::string>& frames, bool loop = false);
    // 异步加载一张图集，成功后调用上面的图集播放接口。
    void playAsync(float interval, const std::string& atlasPath, const std::vector<std::string>& frames, bool loop = false);


    /**
     * @brief 暂停/恢复：暂停时定格在当前帧，恢复后从当前帧继续
     */
    void pause() { _m_playing = false; }
    void resume() { if (!_m_frames.empty()) _m_playing = true; }
    void setPlaybackSpeed(float speed) { _m_playbackSpeed = speed; }
    void setPlaybackBlocked(std::function<bool()> blocked) { _playbackBlocked = blocked; }

    /**
     * @brief 设置中间帧回调，动画播放到一半(帧索引==帧数/2)时触发一次
     */
    void setMidCallback(std::function<void()> callback);

private:
    void _cancelAsyncLoad();
    bool _beginAsync(const std::vector<std::string>& frames);
    void _startPlayback(float interval, Boo::AtlasAsset* atlas, const std::vector<std::string>& frames, bool loop);
    void _applyCurrentFrame();
    Boo::AtlasAsset *_m_atlas = nullptr;
    std::vector<std::string> _m_frames;   // 图片路径或atlas中的frame名称
    float _m_interval;                    // 每张图片间隔(秒)
    float _m_playbackSpeed = 1.0f;
    float _m_elapsed;                     // 当前帧已播放时间(秒)
    int _m_curIndex;                      // 当前帧索引
    bool _m_playing;                      // 是否正在播放
    bool _m_loop;                         // 是否循环播放
    std::function<void()> _onMidCallback; // 中间帧回调(触发一次后清除)
    std::function<bool()> _playbackBlocked;
    int _m_asyncLoadId = -1;             // 散图批量加载或单张图集加载任务
    unsigned int _m_requestGeneration = 0;
};

REGISTER_COMPONENT(UIFrameAnimation, "UIFrameAnimation")

#endif // UI_FRAME_ANIMATION_H
