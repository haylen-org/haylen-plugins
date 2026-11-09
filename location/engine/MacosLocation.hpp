#pragma once

#include <cstdint>
#include <string_view>

#include "LocationBridge.hpp"

namespace location {

// The desktop half of the Location plugin on macOS, which runs in the desktop player. Core Location gives the location only to an app whose bundle holds an `Info.plist` with "NSLocationUsageDescription", and the player runs without a bundle of its own, so every method and permission answers `unsupported` with the way to the macOS app, whose Swift part reads the location.
class MacosLocation final {
  public:
    static constexpr const auto& kMethods = LocationBridge::kMethods;

    explicit MacosLocation(LocationBridge value);

    void handle(const HaylenPlatformNativeCallsCall& call) const;
    void cancel(std::uint64_t call) const;

  private:
    static constexpr std::string_view kWithoutBundle = "The desktop player runs without an app bundle, and Core Location gives the location only to an app whose Info.plist holds \"NSLocationUsageDescription\". Run the macOS app with \"haylen app run --target macos\".";

    LocationBridge bridge;
};

} // namespace location
