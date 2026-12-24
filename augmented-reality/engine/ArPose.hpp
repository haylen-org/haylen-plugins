#pragma once

#include <array>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenXr.h>

namespace augmented_reality_plugin {

// A place and a turn in meters, which the runtime moves its spaces, its camera and what the system tracks with.
class ArPose final {
  public:
    ArPose() noexcept = default;
    ArPose(HaylenVec3 place, HaylenQuat turn) noexcept : position(place), orientation(turn) {}

    // The pose of a matrix of four columns that turns and moves without a scale, as ARKit gives its poses.
    [[nodiscard]] static ArPose fromColumns(const std::array<float, 16>& columns) noexcept;

    // The pose of a point of a surface, whose `y` axis is the normal of the surface, of length 1, and whose negative `z` axis points along a ray as the surface lets it.
    [[nodiscard]] static ArPose onSurface(HaylenVec3 point, HaylenVec3 normal, HaylenVec3 ray) noexcept;

    // The pose at the same place that looks the same way along the ground and stands upright, as the spaces of a session do.
    [[nodiscard]] ArPose upright() const noexcept;

    // The pose at the same place whose turn counts from the one of `rest`, so a pose that is turned as `rest` has no turn.
    [[nodiscard]] ArPose turnFrom(const ArPose& rest) const noexcept;

    // The pose at the same place that looks the other way, half a turn around its own up axis.
    [[nodiscard]] ArPose turnAround() const noexcept;

    [[nodiscard]] HaylenVec3 getPosition() const noexcept {
        return position;
    }

    [[nodiscard]] HaylenQuat getOrientation() const noexcept {
        return orientation;
    }

    // The pose of a child of this pose in the space this pose lies in.
    [[nodiscard]] ArPose compose(const ArPose& child) const noexcept;
    [[nodiscard]] ArPose inverse() const noexcept;
    [[nodiscard]] HaylenVec3 apply(HaylenVec3 point) const noexcept;
    [[nodiscard]] HaylenVec3 rotate(HaylenVec3 vector) const noexcept;
    [[nodiscard]] HaylenXrSessionPose toPose() const noexcept;

    [[nodiscard]] static HaylenVec3 add(HaylenVec3 first, HaylenVec3 second) noexcept;
    [[nodiscard]] static HaylenVec3 scale(HaylenVec3 vector, float factor) noexcept;
    [[nodiscard]] static float dot(HaylenVec3 first, HaylenVec3 second) noexcept;
    [[nodiscard]] static float getLength(HaylenVec3 vector) noexcept;
    [[nodiscard]] static HaylenVec3 cross(HaylenVec3 first, HaylenVec3 second) noexcept;
    [[nodiscard]] static HaylenVec3 normalize(HaylenVec3 vector) noexcept;

  private:
    [[nodiscard]] static HaylenQuat multiply(HaylenQuat first, HaylenQuat second) noexcept;
    [[nodiscard]] static HaylenQuat conjugate(HaylenQuat value) noexcept;

    HaylenVec3 position{0.0F, 0.0F, 0.0F};
    HaylenQuat orientation{0.0F, 0.0F, 0.0F, 1.0F};
};

} // namespace augmented_reality_plugin
