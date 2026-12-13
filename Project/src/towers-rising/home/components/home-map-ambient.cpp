#include "../../core/sprite-resource.h"
#include "home-map-ambient.h"
#include "../../core/components/ui-frame-animation.h"
#include "core/scene/node-2d.h"
#include "core/renderer/ui/ui-sprite.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace {
Boo::Node2D* makeSprite(Boo::Node2D* parent, const std::string& name,
    float x, float y, float size, const std::string& path)
{
    auto* node = new Boo::Node2D(name);
    node->setPosition(x, y, 0);
    node->setAnchor(0.5f, 0.5f);
    parent->addChild(node);
    auto* sprite = dynamic_cast<Boo::UISprite*>(node->addComponent("UISprite"));
    // sprite->setMaterial("shader/ui.mtl");
    sprite->setSizeMode(Boo::ESizeMode::Custom);
    SpriteResource::apply(sprite, path, true); // 花瓣/动物首帧非预载，异步加载
    node->setSize(size, size);
    return node;
}

void playLoop(Boo::Node2D* node, const char* folder, float interval)
{
    std::vector<std::string> frames;
    for (int i = 0; i < 8; ++i) frames.push_back(std::to_string(i) + ".png");
    auto* animation = dynamic_cast<UIFrameAnimation*>(node->addComponent("UIFrameAnimation"));
    // 序列帧非预载：先异步加载全部帧，加载完成后自动激活播放
    animation->playAsync(interval, SpriteResource::assetPath(folder), frames, true);
}
}

HomeMapAmbient::HomeMapAmbient(std::string name, Boo::Node* node, std::string uuid)
    : Boo::Component(name, node, uuid) {}

void HomeMapAmbient::OnAwake()
{
    auto* node = dynamic_cast<Boo::Node2D*>(getNode());
    if (!node) return;
    if (node->getName() == "BattlePetals") {
        _petals.resize(22);
        _createPetals(node);
        return;
    }
    _petals.resize(14);
    auto* birds = new Boo::Node2D("Birds");
    node->addChild(birds);
    _createBirds(birds);
    auto* map = node->getParent();
    auto* animals = map ? dynamic_cast<Boo::Node2D*>(map->getChildByName("Animals")) : nullptr;
    if (animals) _createRooster(animals);
    auto* petals = new Boo::Node2D("Petals");
    node->addChild(petals);
    _createPetals(petals);
}

void HomeMapAmbient::_createPetals(Boo::Node2D* parent)
{
    std::mt19937 random(std::random_device{}());
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    for (size_t i = 0; i < _petals.size(); ++i) {
        auto& petal = _petals[i];
        petal.x = -720.0f + unit(random) * 1440.0f;
        // 从第一帧起均匀散布在地图，而不是全部堆在顶部。
        petal.y = -720.0f + unit(random) * 1440.0f;
        petal.speed = 28.0f + unit(random) * 20.0f;
        petal.drift = -14.0f + unit(random) * 8.0f;
        petal.phase = unit(random) * 6.2831853f;
        petal.angle = unit(random) * 360.0f;
        petal.node = makeSprite(parent, "Petal" + std::to_string(i), petal.x, petal.y,
            18.0f + unit(random) * 10.0f, "images/home/home-atlas.atlas#petal.png");
        petal.node->setEulerAngles(0, 0, petal.angle);
    }
}

void HomeMapAmbient::_createBirds(Boo::Node2D* parent)
{
    struct Flight { float x, y, speed, interval, direction, phase; };
    static const Flight flights[] = {
        {-720, 280, 54, 0.09f,  1, 0.0f},
        { 760, 555, 33, 0.12f, -1, 3.9f},
    };
    for (size_t i = 0; i < _birds.size(); ++i) {
        const auto& flight = flights[i];
        auto& bird = _birds[i];
        bird.x = flight.x;
        bird.y = flight.y;
        bird.speed = flight.speed;
        bird.direction = flight.direction;
        bird.phase = flight.phase;
        bird.node = makeSprite(parent, "Bird" + std::to_string(i), bird.x, bird.y,
            42, "");
        playLoop(bird.node, "images/animal/bird/bird-atlas.atlas#", flight.interval);
    }
    _updateBirds(0);
}

void HomeMapAmbient::_createRooster(Boo::Node2D* parent)
{
    _rooster = makeSprite(parent, "Rooster", kRoosterCenterX, kRoosterCenterY, 47.25f,
        "");
    playLoop(_rooster, "images/animal/rooster/rooster-atlas.atlas#", 0.48f);
}

void HomeMapAmbient::_updateRooster(float deltaTime)
{
    if (!_rooster || deltaTime <= 0.0f) return;
    if (_roosterWait > 0.0f) {
        _roosterWait = std::max(0.0f, _roosterWait - deltaTime);
        return;
    }

    const float dx = _roosterTargetX - _roosterX;
    const float dy = _roosterTargetY - _roosterY;
    const float distance = std::sqrt(dx * dx + dy * dy);
    if (distance < 0.01f) {
        static std::mt19937 random(std::random_device{}());
        std::uniform_real_distribution<float> unit(0.0f, 1.0f);
        // 以(185,-65)为中心，X半径30、Y半径15；直线移动始终留在椭圆内。
        do {
            const float angle = unit(random) * 6.2831853f;
            const float radius = 15.0f * std::sqrt(unit(random));
            _roosterTargetX = kRoosterCenterX + 2.0f * radius * std::cos(angle);
            _roosterTargetY = kRoosterCenterY + radius * std::sin(angle);
        } while (std::hypot(_roosterTargetX - _roosterX, _roosterTargetY - _roosterY) < 4.0f);
        _roosterWait = 0.7f + unit(random) * 1.8f;
        return;
    }

    const float step = std::min(3.0f * deltaTime, distance);
    _roosterX += dx / distance * step;
    _roosterY += dy / distance * step;
    _rooster->setPosition(_roosterX, _roosterY, 0);
    if (std::abs(dx) > 0.001f) {
        _rooster->setScale(dx > 0.0f ? 1.0f : -1.0f, 1.0f, 1.0f);
    }
}

void HomeMapAmbient::_updateBirds(float deltaTime)
{
    for (auto& bird : _birds) {
        if (!bird.node) continue;
        bird.x += bird.direction * bird.speed * deltaTime;
        // 飞出地图边缘后从另一侧复用，转移发生在画面之外，数量始终保持2只。
        if (bird.x > 900.0f) bird.x -= 1800.0f;
        if (bird.x < -900.0f) bird.x += 1800.0f;
        const float y = bird.y + 8.0f * std::sin(_time * 0.7f + bird.phase);
        // 高处视为远景：小、慢；低处视为近景：大、快。等比缩放避免挤压序列帧。
        const float depth = std::clamp((y - 280.0f) / 360.0f, 0.0f, 1.0f);
        const float scale = 1.10f - 0.50f * depth;
        bird.node->setPosition(bird.x, y, 0);
        bird.node->setScale(bird.direction * scale, scale, 1);
    }
}

void HomeMapAmbient::Update(float deltaTime)
{
    // 长时间切后台返回时不把粒子瞬间推进很远。
    const float dt = std::clamp(deltaTime, 0.0f, 0.1f);
    _time = std::fmod(_time + dt, 628.31853f);
    _updateBirds(dt);
    _updateRooster(dt);
    for (auto& petal : _petals) {
        if (!petal.node) continue;
        petal.x += (petal.drift + 12.0f * std::sin(_time * 0.8f + petal.phase)) * dt;
        petal.y -= petal.speed * dt;
        petal.angle = std::fmod(petal.angle + 22.0f * dt, 360.0f);
        if (petal.y < -820.0f) petal.y += 1640.0f;
        if (petal.x < -820.0f) petal.x += 1640.0f;
        if (petal.x > 820.0f) petal.x -= 1640.0f;
        petal.node->setPosition(petal.x, petal.y, 0);
        petal.node->setEulerAngles(0, 0, petal.angle);
        petal.node->setScale(0.65f + 0.35f * std::cos(_time * 1.4f + petal.phase), 1, 1);
    }
}
