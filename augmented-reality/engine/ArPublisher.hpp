#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenGpu.h>
#include <haylen/contract/c/HaylenXr.h>

#include "ArHarmonics.hpp"
#include "ArPose.hpp"

namespace augmented_reality_plugin {

// Publishes what the system tracks through the `Tracking` of a session, turned from the world of the system into the space of the session. Every function throws an `ArFailure` with the sentence of the engine for a value that the engine refuses.
class ArPublisher final {
  public:
    // The terms of the texture coordinates of an image at a point of the view, from (0, 0) at its top left to (1, 1) at its bottom right, each `x * across + y * down + z`.
    struct Terms {
        HaylenVec3 u{1.0F, 0.0F, 0.0F};
        HaylenVec3 v{0.0F, 1.0F, 0.0F};

        // The terms of the coordinates that three corners of the view take, its top left, its top right and its bottom left.
        [[nodiscard]] static Terms fromCorners(HaylenVec2 topLeft, HaylenVec2 topRight, HaylenVec2 bottomLeft) noexcept {
            return {.u = {topRight.x - topLeft.x, bottomLeft.x - topLeft.x, topLeft.x}, .v = {topRight.y - topLeft.y, bottomLeft.y - topLeft.y, topLeft.y}};
        }
    };

    // Pixels in the memory of the process, whose rows lie `stride` bytes apart.
    struct Pixels {
        std::span<const std::uint8_t> bytes;
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        std::uint32_t stride = 0;
    };

    // The light of the room in lux, whose strongest light travels along `mainDirection` in the world of the system.
    struct Light {
        float ambientIntensity = 0.0F;
        HaylenColor ambientColor{1.0F, 1.0F, 1.0F, 1.0F};
        float mainIntensity = 0.0F;
        HaylenColor mainColor{1.0F, 1.0F, 1.0F, 1.0F};
        HaylenVec3 mainDirection{0.0F, -1.0F, 0.0F};
        std::optional<ArHarmonics::Coefficients> harmonics;
    };

    // A joint of the body of a person, turned from the pose of a T that looks along the negative z axis, or one that the system does not follow now.
    struct Joint {
        ArPose pose;
        bool tracked = false;
    };

    // The joints of a body and the weights of the expressions of a face, in the order of `setBody` and `setFace` of the contract.
    static constexpr std::size_t kJoints = 22;
    static constexpr std::size_t kExpressions = 52;

    // The illuminance in lux under which the camera shows a white surface as white, whatever its automatic exposure, since both systems measure the light of the room by that exposure. The exposure `math.pi / 500` of the camera of the app shows the surfaces of the app under it the same way.
    static constexpr float kWhiteIlluminance = 500.0F;

    explicit ArPublisher(HaylenObject published) noexcept : tracking(published) {}

    // Sets where the world of the system lies in the space of the session, which everything that is published from then on takes.
    void place(const ArPose& world) noexcept {
        toSession = world;
    }

    void setPlane(std::uint64_t id, const ArPose& pose, std::uint32_t alignment, std::string_view label, std::span<const HaylenVec2> outline);

    // Takes out a plane, and leaves one that was never published alone, since a system tells of planes whose outline is not known yet.
    void removePlane(std::uint64_t id);
    void setMesh(std::uint64_t id, const ArPose& pose, std::span<const HaylenVec3> vertices, std::span<const std::uint32_t> indices);
    void removeMesh(std::uint64_t id);
    void setAnchor(std::uint64_t id, const ArPose& pose, bool tracked);
    void setHits(std::uint64_t test, std::span<const HaylenXrTrackingHit> hits);

    // Hands over the image of the camera in a buffer of the GPU, whose callback the engine releases once it let go of the buffer, and answers whether the graphics API of the app imports it.
    [[nodiscard]] bool setCamera(const Terms& terms, const HaylenGpuPlatformFrame& frame, double timestamp, HaylenCallback released);

    // Copies the image of the camera in RGBA.
    void setCameraPixels(const Terms& terms, const Pixels& pixels, double timestamp);
    void setLight(const Light& light);
    void removeLight();

    // Copies the distances along the axis of the view, in the unit of `HaylenXrTrackingDepthUnit`.
    void setDepth(const Terms& terms, const Pixels& pixels, std::uint32_t unit);
    void removeDepth();
    void setBody(const std::array<Joint, kJoints>& joints);
    void removeBody();

    // Publishes a face, whose head looks upright along the negative z axis without a turn.
    void setFace(const ArPose& head, const std::array<float, kExpressions>& weights);
    void removeFace();

  private:
    template <typename Call> HaylenResult ask(std::initializer_list<HaylenResult> accepted, Call&& call) const;
    // The location of a pose of the system in the space of the session.
    [[nodiscard]] HaylenXrSessionLocation locate(const ArPose& pose, bool tracked) const noexcept;
    [[nodiscard]] const HaylenXrTrackingTable& getTable() const noexcept {
        return *static_cast<const HaylenXrTrackingTable*>(tracking.table);
    }

    HaylenObject tracking;
    ArPose toSession;
    std::vector<std::uint64_t> planes;
    std::vector<std::uint64_t> meshes;
    bool lit = false;
    bool deep = false;
    bool embodied = false;
    bool faced = false;
};

} // namespace augmented_reality_plugin
