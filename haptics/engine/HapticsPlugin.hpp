#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "HapticsBridge.hpp"

namespace haptics {

// The desktop half of the Haptics plugin on macOS, Windows and Linux, which answers its methods on the frame thread. A Mac plays the feedback of its Force Touch trackpad, and no desktop has a vibration motor.
class HapticsPlugin final {
  public:
    static constexpr std::array<std::string_view, 4> kMethods{"haptics.vibrate", "haptics.impact", "haptics.selection", "haptics.notification"};

    explicit HapticsPlugin(HapticsBridge value);

    void handle(const HaylenPlatformNativeCallsCall& call) const;
    // Every method answers before a cancel of the app matters.
    void cancel(std::uint64_t call) const;

  private:
    void vibrate(std::uint64_t call) const;
    void impact(std::uint64_t call) const;
    void selection(std::uint64_t call) const;
    void notification(std::uint64_t call) const;

    void succeed(std::uint64_t call) const;
    void failUnsupported(std::uint64_t call, std::string_view message) const;

    HapticsBridge bridge;
};

} // namespace haptics
