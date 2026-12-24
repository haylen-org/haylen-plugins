#pragma once

#include <memory>
#include <string_view>

#include <haylen/contract/HaylenContract.h>

#include "ArFeatures.hpp"
#include "ArInquiry.hpp"
#include "ArTracker.hpp"

namespace augmented_reality_plugin {

// The augmented reality of the system that the app runs on, ARKit on iOS and iPadOS and ARCore on Android.
class ArPlatform {
  public:
    ArPlatform() = default;
    ArPlatform(const ArPlatform&) = delete;
    ArPlatform& operator=(const ArPlatform&) = delete;
    virtual ~ArPlatform() = default;

    // Makes the platform of the system, over the service `haylen.platform.NativeHandles` of the engine.
    [[nodiscard]] static std::unique_ptr<ArPlatform> create(HaylenObject handles);

    // The name of the runtime, which `session.runtime` reads.
    [[nodiscard]] virtual std::string_view getName() const noexcept = 0;

    // Asks whether the device runs augmented reality and holds the camera, without asking the person for anything, so an answer of `Prompt` says that a session asks the person first.
    [[nodiscard]] virtual std::unique_ptr<ArInquiry> askSupport() = 0;

    // Asks the person for the camera, and for what else the system needs, before a session.
    [[nodiscard]] virtual std::unique_ptr<ArInquiry> askAccess() = 0;

    // Starts tracking with the features, of which it refuses the ones that the device lacks. Throws an `ArFailure` when the system does not start.
    [[nodiscard]] virtual std::unique_ptr<ArTracker> start(ArFeatures& features) = 0;
};

} // namespace augmented_reality_plugin
