#pragma once

#include <array>
#include <string_view>
#include <vector>

namespace augmented_reality_plugin {

// The features that a session enables, by the names that an app asks for them with in `xr.requestSessionAsync`.
class ArFeatures final {
  public:
    static constexpr std::string_view kHitTest = "hitTest";
    static constexpr std::string_view kPlanes = "planeDetection";
    static constexpr std::string_view kMeshes = "meshDetection";
    static constexpr std::string_view kAnchors = "anchors";
    static constexpr std::string_view kLight = "lightEstimation";
    static constexpr std::string_view kDepth = "depthSensing";
    static constexpr std::string_view kCamera = "cameraAccess";
    static constexpr std::string_view kBody = "bodyTracking";
    static constexpr std::string_view kFace = "faceTracking";
    static constexpr std::array<std::string_view, 9> kNames{kHitTest, kPlanes, kMeshes, kAnchors, kLight, kDepth, kCamera, kBody, kFace};

    // Asks for a feature, once however often it is named. Throws an `ArFailure` for a required feature that the plugin does not know, while an optional one that it does not know stays out.
    void add(std::string_view name, bool required);

    // Takes out a feature that the device lacks, with the sentence that says why. Throws an `ArFailure` with that sentence for a feature that the app requires.
    void refuse(std::string_view name, std::string_view reason);

    // Takes out one of two features that the system does not run at once, with the sentence that says why: `first` where the app requires `second` alone, and `second` otherwise. Throws an `ArFailure` with that sentence for an app that requires both, and does nothing for a session that asks for one of them.
    void separate(std::string_view first, std::string_view second, std::string_view reason);

    [[nodiscard]] bool has(std::string_view name) const noexcept;

    [[nodiscard]] const std::vector<std::string_view>& getEnabled() const noexcept {
        return enabled;
    }

  private:
    [[nodiscard]] bool needs(std::string_view name) const noexcept;

    std::vector<std::string_view> enabled;
    std::vector<std::string_view> needed;
};

} // namespace augmented_reality_plugin
