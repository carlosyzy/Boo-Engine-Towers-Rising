#pragma once
#include "boo.h"
#include "core/asset/asset-manager.h"
#include "core/asset/atlas-asset.h"
#include "core/asset/texture-asset.h"
#include "core/renderer/ui/ui-sprite.h"
#include <string>
#include <utility>

// Project resource references: a texture path, or "path.atlas#frame.png".
// Config values remain references; only assetPath() is submitted to AssetManager.
namespace SpriteResource {
inline std::string assetPath(const std::string& reference) {
    return reference.substr(0, reference.find('#'));
}
inline std::string frameName(const std::string& reference) {
    const auto separator = reference.find('#');
    return separator == std::string::npos ? reference : reference.substr(separator + 1);
}
inline Boo::AtlasAsset* atlas(const std::string& reference) {
    return dynamic_cast<Boo::AtlasAsset*>(Boo::assetManager->getAsset(assetPath(reference)));
}
inline std::string frame(const std::string& base, int index) {
    if (base.find('#') != std::string::npos)
        return base + std::to_string(index) + ".png";
    return base + (base.empty() || base.back() == '/' ? "" : "/") + std::to_string(index) + ".png";
}
inline void apply(Boo::UISprite* sprite, const std::string& reference, bool async = false) {
    if (!sprite || reference.empty()) return;
    const auto separator = reference.find('#');
    if (separator == std::string::npos) {
        if (async) sprite->setTextureAsync(reference);
        else sprite->setTexture(reference);
    } else {
        const auto path = reference.substr(0, separator);
        const auto name = reference.substr(separator + 1);
        if (async) sprite->setAtlasFrameAsync(path, name);
        else sprite->setAtlasFrame(path, name);
    }
}
inline bool ready(const std::string& reference) {
    auto* asset = Boo::assetManager->getAsset(assetPath(reference));
    const auto separator = reference.find('#');
    if (separator == std::string::npos)
        return dynamic_cast<Boo::TextureAsset*>(asset) != nullptr;
    auto* atlas = dynamic_cast<Boo::AtlasAsset*>(asset);
    if (!atlas || !atlas->getTextureAsset()) return false;
    const auto& frame = atlas->getAtlasFrame(reference.substr(separator + 1));
    return frame.sourceWidth > 0 && frame.sourceHeight > 0;
}
inline std::pair<int, int> originalSize(const std::string& reference) {
    const auto separator = reference.find('#');
    auto* asset = Boo::assetManager->getAsset(assetPath(reference));
    if (separator != std::string::npos) {
        auto* atlas = dynamic_cast<Boo::AtlasAsset*>(asset);
        if (atlas) {
            const auto& frame = atlas->getAtlasFrame(reference.substr(separator + 1));
            return {frame.sourceWidth, frame.sourceHeight};
        }
    } else if (auto* texture = dynamic_cast<Boo::TextureAsset*>(asset)) {
        return {texture->getWidth(), texture->getHeight()};
    }
    return {0, 0};
}
}
