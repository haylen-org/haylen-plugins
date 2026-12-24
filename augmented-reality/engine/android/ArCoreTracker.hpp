#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include <android/hardware_buffer.h>
#include <arcore_c_api.h>

#include "../ArFeatures.hpp"
#include "../ArTracker.hpp"
#include "ArCoreJava.hpp"
#include "ArRelease.hpp"

namespace augmented_reality_plugin {

// Follows the device and the room with ARCore through its C interface on the frame thread. The image of the camera comes in a buffer of the GPU, which the engine draws without a copy where the driver of its graphics API samples the video of a camera, and is converted from the memory of the process elsewhere.
class ArCoreTracker final : public ArTracker {
  public:
    ArCoreTracker(std::shared_ptr<ArCoreJava> module, ArFeatures& asked);
    ~ArCoreTracker() override;

    [[nodiscard]] std::optional<Sight> read(HaylenVec2 size) override;
    [[nodiscard]] std::optional<float> getFloor() const override;
    void publish(ArPublisher& publisher, bool everything) override;
    void cast(HaylenVec3 origin, HaylenVec3 direction, std::uint32_t kinds, std::vector<Hit>& hits) override;
    [[nodiscard]] std::uint64_t addAnchor(const ArPose& pose) override;
    [[nodiscard]] bool removeAnchor(std::uint64_t anchor) override;
    void pause() override;
    void resume() override;
    [[nodiscard]] std::uint64_t getNative(std::string_view name) const noexcept override;

  private:
    using Session = std::unique_ptr<ArSession, ArRelease<&ArSession_destroy>>;
    using Config = std::unique_ptr<ArConfig, ArRelease<&ArConfig_destroy>>;
    using Frame = std::unique_ptr<ArFrame, ArRelease<&ArFrame_destroy>>;
    using Camera = std::unique_ptr<ArCamera, ArRelease<&ArCamera_release>>;
    using Place = std::unique_ptr<::ArPose, ArRelease<&ArPose_destroy>>;
    using Anchor = std::unique_ptr<ArAnchor, ArRelease<&ArAnchor_release>>;
    using Trackable = std::unique_ptr<ArTrackable, ArRelease<&ArTrackable_release>>;
    using Trackables = std::unique_ptr<ArTrackableList, ArRelease<&ArTrackableList_destroy>>;
    using Hits = std::unique_ptr<ArHitResultList, ArRelease<&ArHitResultList_destroy>>;
    using HitResult = std::unique_ptr<ArHitResult, ArRelease<&ArHitResult_destroy>>;
    using LightEstimate = std::unique_ptr<ArLightEstimate, ArRelease<&ArLightEstimate_destroy>>;
    using Image = std::unique_ptr<ArImage, ArRelease<&ArImage_release>>;

    // A plane under the number that the engine knows it by, which ARCore keeps at one address while the tracker holds it.
    struct Plane {
        std::uint64_t id = 0;
        Trackable trackable;
        bool changed = false;
    };

    struct Placed {
        std::uint64_t id = 0;
        Anchor anchor;
    };

    void configure(ArFeatures& asked);
    void turn(HaylenVec2 size);
    void takePlanes(ArPublisher& publisher);
    void publishPlane(ArPublisher& publisher, const Plane& plane);
    void publishCamera(ArPublisher& publisher);
    [[nodiscard]] bool shareCamera(ArPublisher& publisher) const;
    void copyCamera(ArPublisher& publisher);
    void publishLight(ArPublisher& publisher);
    void publishDepth(ArPublisher& publisher) const;

    [[nodiscard]] ArPose toPose(const ::ArPose& value) const;
    [[nodiscard]] ArTrackingState getState(const ArTrackable& trackable) const;
    [[nodiscard]] ArPose getMiddle(ArTrackable& plane) const;
    [[nodiscard]] ArPublisher::Terms getTerms(ArCoordinates2dType image) const;
    [[nodiscard]] std::uint64_t findPlane(ArTrackable& trackable, const ::ArPose& pose) const;
    [[nodiscard]] bool hasNormal(ArTrackable& point) const;

    static void check(ArStatus status);
    static void letGo(void* buffer) noexcept;
    static HaylenResult ignore(void* user, const HaylenStruct* arguments, HaylenError* error) noexcept;

    std::shared_ptr<ArCoreJava> java;
    ArFeatures features;
    Session session;
    Frame frame;
    Place place;
    Trackables updated;
    Hits results;
    HitResult result;
    LightEstimate estimate;
    std::vector<Plane> planes;
    std::vector<Placed> placed;
    std::uint64_t nextId = 1;
    Sight sight;
    std::int64_t seenTime = 0;
    bool fresh = false;
    bool copies = false;
    int rotation = -1;
    HaylenVec2 seenSize{};
    std::vector<float> polygon;
    std::vector<HaylenVec2> outline;
    std::vector<std::uint8_t> pixels;
};

} // namespace augmented_reality_plugin
