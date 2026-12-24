#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenXr.h>
#include <haylen/core/ContractCallback.hpp>

#include "ArFailure.hpp"
#include "ArFeatures.hpp"
#include "ArInquiry.hpp"
#include "ArPlatform.hpp"
#include "ArPose.hpp"
#include "ArPublisher.hpp"
#include "ArTracker.hpp"

namespace augmented_reality_plugin {

class ArRuntime;

// A session of augmented reality on the screen of a phone or a tablet, which the tracker of the system follows. It has one view, which the engine draws into the window over the image of the camera. It opens in the state `idle`, asks the person for the camera, starts the tracker, runs until the app closes it, and tells the engine every step on the frame thread.
class ArSession final {
  public:
    ArSession(ArRuntime& owner, haylen::core::ContractCallback reports, HaylenObject published, std::uint32_t frame, ArFeatures asked);
    ArSession(const ArSession&) = delete;
    ArSession& operator=(const ArSession&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&kTable, this};
    }

    // Moves the session one step on, and takes the newest frame of the camera while it runs.
    void update();

    // Lets go of the camera while the app is in the background, and takes it again once the app is back.
    void setActive(bool value);

  private:
    struct HitTest {
        std::uint64_t id = 0;
        std::uint32_t space = 0;
        HaylenVec3 origin{};
        HaylenVec3 direction{};
        std::uint32_t kinds = 0;
    };

    // Where the eyes of a standing person hold the device over the floor in meters, which gives the floor until the system finds it.
    static constexpr float kEyeHeight = 1.4F;

    // How far under the device a level surface lies at least to be the floor, and how far the floor moves before the spaces on it follow.
    static constexpr float kFloorDepth = 0.4F;
    static constexpr float kFloorStep = 0.02F;

    [[nodiscard]] bool isRunning() const noexcept {
        return state == HAYLEN_XR_SESSION_STATE_FOCUSED;
    }

    void advance();
    void open();
    bool follow();
    bool settleSpaces();
    void publishHits();
    void report(std::uint32_t value);
    void send(const HaylenXrSessionEvent& event) const;
    void refuse(std::uint32_t kind, const std::string& message);
    void lose(const ArFailure& failure);
    [[nodiscard]] ArPose getSpace(std::uint32_t space) const noexcept;
    [[nodiscard]] const ArSession& requireView(std::uint32_t index) const;
    [[nodiscard]] ArTracker& requireTracker() const;

    static std::uint32_t getState(void* self) noexcept;
    static HaylenResult beginFrame(void* self, HaylenXrSessionFrame* result, HaylenError* error) noexcept;
    static HaylenResult getView(void* self, std::uint32_t index, HaylenXrSessionView* result, HaylenError* error) noexcept;
    static HaylenResult getTarget(void* self, std::uint32_t index, HaylenXrSessionTarget* result, HaylenError* error) noexcept;
    static HaylenResult addLayer(void* self, const HaylenXrSessionLayerShape* shape, std::uint64_t* result, HaylenError* error) noexcept;
    static HaylenResult updateLayer(void* self, std::uint64_t layer, const HaylenXrSessionLayerShape* shape, HaylenError* error) noexcept;
    static HaylenResult getLayerTarget(void* self, std::uint64_t layer, std::uint32_t face, HaylenXrSessionTarget* result, HaylenError* error) noexcept;
    static HaylenResult removeLayer(void* self, std::uint64_t layer, HaylenError* error) noexcept;
    static HaylenResult locate(void* self, std::uint32_t space, std::uint32_t base, HaylenXrSessionLocation* result, HaylenError* error) noexcept;
    static std::uint32_t getBoundsCount(void* self) noexcept;
    static HaylenResult getBoundsPoint(void* self, std::uint32_t index, HaylenVec2* result, HaylenError* error) noexcept;
    static std::uint32_t getInputCount(void* self) noexcept;
    static HaylenResult getInputSource(void* self, std::uint32_t index, HaylenXrSessionInputSource* result, HaylenError* error) noexcept;
    static HaylenResult getInputProfile(void* self, std::uint32_t index, HaylenString* result, HaylenError* error) noexcept;
    static HaylenResult pulse(void* self, std::uint64_t input, float strength, float seconds, HaylenError* error) noexcept;
    static HaylenResult requestModels(void* self, const HaylenString* extensions, std::size_t extensionsCount, HaylenError* error) noexcept;
    static std::uint32_t getModelCount(void* self) noexcept;
    static HaylenResult getModel(void* self, std::uint32_t index, HaylenXrSessionModel* result, HaylenError* error) noexcept;
    static HaylenResult getModelData(void* self, std::uint64_t model, HaylenBytes* result, HaylenError* error) noexcept;
    static HaylenResult getModelNodeName(void* self, std::uint64_t model, std::uint32_t node, HaylenString* result, HaylenError* error) noexcept;
    static HaylenResult getModelNode(void* self, std::uint64_t model, std::uint32_t node, HaylenXrSessionModelNode* result, HaylenError* error) noexcept;
    static std::uint32_t getActionCount(void* self) noexcept;
    static HaylenResult getActionName(void* self, std::uint32_t index, HaylenString* result, HaylenError* error) noexcept;
    static HaylenResult getActionState(void* self, std::uint32_t index, HaylenXrSessionActionState* result, HaylenError* error) noexcept;
    static std::uint32_t getFeatureCount(void* self) noexcept;
    static HaylenResult getFeature(void* self, std::uint32_t index, HaylenString* result, HaylenError* error) noexcept;
    static std::uint32_t getBlendModeCount(void* self) noexcept;
    static HaylenResult getOfferedBlendMode(void* self, std::uint32_t index, std::uint32_t* result, HaylenError* error) noexcept;
    static std::uint32_t getBlendMode(void* self) noexcept;
    static HaylenResult setBlendMode(void* self, std::uint32_t mode, HaylenError* error) noexcept;
    static HaylenResult addAnchor(void* self, const HaylenXrSessionPose* pose, std::uint64_t* result, HaylenError* error) noexcept;
    static HaylenResult removeAnchor(void* self, std::uint64_t anchor, HaylenError* error) noexcept;
    static HaylenResult addHitTest(void* self, const HaylenXrSessionHitTest* test, std::uint64_t* result, HaylenError* error) noexcept;
    static HaylenResult removeHitTest(void* self, std::uint64_t test, HaylenError* error) noexcept;
    static HaylenResult getNative(void* self, HaylenString name, std::uint64_t* result, HaylenError* error) noexcept;
    static HaylenResult endFrame(void* self, HaylenError* error) noexcept;
    static std::uint32_t getFrameRateCount(void* self) noexcept;
    static HaylenResult getOfferedFrameRate(void* self, std::uint32_t index, float* result, HaylenError* error) noexcept;
    static float getFrameRate(void* self) noexcept;
    static HaylenResult requestFrameRate(void* self, float rate, HaylenError* error) noexcept;
    static HaylenResult requestViewScale(void* self, float scale, HaylenError* error) noexcept;
    static float getFoveation(void* self) noexcept;
    static HaylenResult setFoveation(void* self, float level, HaylenError* error) noexcept;
    static void setDepthRange(void* self, float nearPlane, float farPlane) noexcept;
    static void close(void* self) noexcept;
    static void release(void* self) noexcept;

    static const HaylenXrSessionTable kTable;

    ArRuntime& runtime;
    haylen::core::ContractCallback events;
    ArPublisher publisher;
    std::uint32_t sessionSpace;
    ArFeatures features;
    std::unique_ptr<ArInquiry> access;
    std::unique_ptr<ArTracker> tracker;
    std::uint32_t state = HAYLEN_XR_SESSION_STATE_IDLE;
    bool closing = false;
    bool active = true;
    bool settled = false;
    ArTracker::Sight sight;
    ArPose origin;
    float floor = 0.0F;
    std::vector<HitTest> hitTests;
    std::uint64_t nextHitTest = 1;
    std::vector<ArTracker::Hit> met;
    std::vector<HaylenXrTrackingHit> hits;
};

} // namespace augmented_reality_plugin
