#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace motion_sensors {

// The way back to the app through the services of the process, which outlive every engine, so every method may run on any thread.
class MotionSensorsBridge final {
  public:
    // The services of the process that the engine part hands the bridge once.
    struct Services {
        HaylenObject replies{};
        HaylenObject nativeHandles{};
    };

    // How the app receives an event: on its own, in the one list of its name in each frame, or kept for the next app while no app runs.
    enum class Delivery { Single, Batched, Retained };

    explicit MotionSensorsBridge(const Services& value);

    // Answers a call of the app once, with JSON text that names each buffer as `{"$bytes": <index>}`.
    void resolve(std::uint64_t call, bool ok, std::string_view json, std::span<const HaylenBytes> buffers = {}) const;
    void emit(std::string_view event, std::string_view json, Delivery delivery = Delivery::Single, std::span<const HaylenBytes> buffers = {}) const;
    // The handles of the window of the app, whose `window` is 0 while no window is open.
    [[nodiscard]] HaylenPlatformNativeHandlesHandles getHandles() const;

  private:
    [[nodiscard]] static HaylenString text(std::string_view value);

    Services services;
};

} // namespace motion_sensors
