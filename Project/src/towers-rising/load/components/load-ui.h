#pragma once
#include "core/component/component.h"
#include "core/component/component-register.h"
#include <functional>

namespace Boo { class AtlasAsset; class Node2D; class UIBMFontText; class UISprite; }

class LoadUI : public Boo::Component {
public:
    LoadUI(std::string name, Boo::Node* node, std::string uuid = "");
    void OnAwake() override;
    void OnEnable() override {}
    void Update(float deltaTime) override;
    void LateUpdate(float deltaTime) override {}
    void OnDisable() override {}
    void OnDestroy() override {}
    void setProgress(int loaded, int total);
    void setBackground(const std::string& path);
    void showTitleLogo();
    void showFailure();
    void setRetryCallback(std::function<void()> callback);
private:
    Boo::UISprite* _background = nullptr;
    Boo::UISprite* _logo = nullptr;
    Boo::AtlasAsset* _logoAtlas = nullptr;
    float _logoElapsed = 0.0f;
    int _logoFrame = 0;
    Boo::Node2D* _fill = nullptr;
    Boo::UIBMFontText* _status = nullptr;
    Boo::UIBMFontText* _hint = nullptr;
    std::function<void()> _onRetry;
    bool _failed = false;
    float _barY = -650.0f;
};

REGISTER_COMPONENT(LoadUI, "LoadUI")
