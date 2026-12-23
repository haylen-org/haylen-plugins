#pragma once

#include <array>

#include <haylen/contract/HaylenContract.h>

#include "ArRuntime.hpp"

namespace augmented_reality {

// The engine part of the plugin, which adds the runtime of augmented reality to the runtimes of XR of the engine and moves its sessions in every frame before the engine reads them.
class AugmentedRealityEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    // An event of the app that the sessions follow, which hands them whether the app holds the camera.
    struct Listener {
        AugmentedRealityEngine* plugin = nullptr;
        bool active = false;
    };

    static constexpr std::array<HaylenString, 1> kBeforeXr{{{"haylen.xr", 9}}};

    AugmentedRealityEngine() = default;

    static AugmentedRealityEngine& getInstance();
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static HaylenResult update(void* self, const HaylenStageContext* context, HaylenError* error);
    static HaylenResult follow(void* user, const HaylenStruct* arguments, HaylenError* error);

    HaylenResult addRuntime(HaylenError* error);
    HaylenResult listen(HaylenString event, Listener& listener, HaylenError* error);

    std::array<HaylenServiceRequirement, 7> requirements{};
    HaylenStageHook hook{};
    HaylenObject lifetimes{};
    HaylenObject types{};
    HaylenObject events{};
    HaylenObject log{};
    HaylenObject window{};
    HaylenObject handles{};
    HaylenObject runtimes{};
    HaylenHandle owner = 0;
    Listener background;
    Listener foreground;
    ArRuntime runtime;
};

} // namespace augmented_reality
