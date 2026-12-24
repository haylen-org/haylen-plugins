#pragma once

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include <haylen/contract/HaylenContract.h>

#include "ArLens.hpp"
#include "ArPose.hpp"
#include "ArPublisher.hpp"

namespace augmented_reality_plugin {

// What follows the device and the room for one session, over ARKit or ARCore, in the world of that system, whose `y` axis points up and whose unit is the meter. Every function runs on the frame thread and throws an `ArFailure` with a sentence once the system stopped tracking for good, such as a camera that another app took.
class ArTracker {
  public:
    // The device in the newest frame of its camera: whether the system knows where it is, its place in the orientation of the screen, the edges of the view of a window of the shape of the app and the moment of the frame in seconds.
    struct Sight {
        bool tracked = false;
        ArPose viewer;
        ArLens lens;
        double time = 0.0;
    };

    // Where a ray meets the world, with the number of the plane that it meets, 0 for none.
    struct Hit {
        ArPose pose;
        std::uint32_t kind = 0;
        std::uint64_t plane = 0;
    };

    ArTracker() = default;
    ArTracker(const ArTracker&) = delete;
    ArTracker& operator=(const ArTracker&) = delete;
    virtual ~ArTracker() = default;

    // Takes the newest frame of the camera for a window of `size` pixels, the one of the last call while the camera has no newer one, or nothing before its first frame.
    [[nodiscard]] virtual std::optional<Sight> read(HaylenVec2 size) = 0;

    // The height of the floor, the lowest level surface that the system found, or nothing before it found one.
    [[nodiscard]] virtual std::optional<float> getFloor() const = 0;

    // Publishes the frame of `read`: the image of the camera, the light and the depth where they changed, the planes, the meshes, the body and the face that changed, or every one with `everything`, and every anchor.
    virtual void publish(ArPublisher& publisher, bool everything) = 0;

    // Adds where a ray along a direction of length 1 meets the world, by the kinds of `HaylenXrSessionHitKind`, one bit each.
    virtual void cast(HaylenVec3 origin, HaylenVec3 direction, std::uint32_t kinds, std::vector<Hit>& hits) = 0;

    // Fixes a place to the world and returns its number.
    [[nodiscard]] virtual std::uint64_t addAnchor(const ArPose& pose) = 0;
    [[nodiscard]] virtual bool removeAnchor(std::uint64_t anchor) = 0;

    // Lets go of the camera while the app is in the background, and takes it again.
    virtual void pause() = 0;
    virtual void resume() = 0;

    // The object of the system by its name in the README of the plugin, 0 for a name that the system does not have.
    [[nodiscard]] virtual std::uint64_t getNative(std::string_view name) const noexcept = 0;

  protected:
    [[nodiscard]] static bool asksFor(std::uint32_t kinds, std::uint32_t kind) noexcept {
        return (kinds & (1U << kind)) != 0;
    }
};

} // namespace augmented_reality_plugin
