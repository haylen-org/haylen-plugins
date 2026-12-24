#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "../engine/ArTracker.hpp"

namespace augmented_reality_plugin {

// A tracker that sees what a test puts into its scene, which the test keeps while the session owns the tracker.
class FakeArTracker final : public ArTracker {
  public:
    struct Scene {
        Sight sight{.tracked = true, .viewer = {}, .lens = {}, .time = 0.0};
        std::optional<float> floor;
        std::vector<Hit> hits;
        std::vector<std::string> calls;
        std::function<void(ArPublisher& publisher, bool everything)> publish;
        std::function<void()> beforeRead;
        HaylenVec2 size{};
        HaylenVec3 origin{};
        HaylenVec3 direction{};
        std::uint32_t kinds = 0;
        std::vector<ArPose> anchors;
        bool living = false;
        bool blind = false;
    };

    explicit FakeArTracker(Scene& seen) noexcept : scene(seen) {
        scene.living = true;
    }

    ~FakeArTracker() override {
        scene.living = false;
    }

    [[nodiscard]] std::optional<Sight> read(HaylenVec2 size) override {
        scene.size = size;
        if (scene.beforeRead) {
            scene.beforeRead();
        }

        return scene.blind ? std::nullopt : std::optional(scene.sight);
    }

    [[nodiscard]] std::optional<float> getFloor() const override {
        return scene.floor;
    }

    void publish(ArPublisher& publisher, bool everything) override {
        if (scene.publish) {
            scene.publish(publisher, everything);
        }
    }

    void cast(HaylenVec3 origin, HaylenVec3 direction, std::uint32_t kinds, std::vector<Hit>& hits) override {
        scene.origin = origin;
        scene.direction = direction;
        scene.kinds = kinds;
        hits = scene.hits;
    }

    [[nodiscard]] std::uint64_t addAnchor(const ArPose& pose) override {
        scene.anchors.push_back(pose);
        return scene.anchors.size();
    }

    [[nodiscard]] bool removeAnchor(std::uint64_t anchor) override {
        return anchor <= scene.anchors.size();
    }

    void pause() override {
        scene.calls.emplace_back("pause");
    }

    void resume() override {
        scene.calls.emplace_back("resume");
    }

    [[nodiscard]] std::uint64_t getNative(std::string_view name) const noexcept override {
        return name == "session" ? 77 : 0;
    }

  private:
    Scene& scene;
};

} // namespace augmented_reality_plugin
