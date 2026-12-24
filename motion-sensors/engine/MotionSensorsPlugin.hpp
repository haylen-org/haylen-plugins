#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "MotionDevice.hpp"
#include "MotionSensorsBridge.hpp"

namespace motion_sensors_plugin {

// The desktop half of the Motion Sensors plugin on macOS, Windows and Linux, which answers the methods of the plugin and sends the readings of the sensors as the batched event `motion-sensors.reading`. Its handlers run on the frame thread, read the parameters that the Lua API of the plugin writes and hand the work to `MotionDevice`, which answers each call once, at once or later from any thread.
class MotionSensorsPlugin final {
  public:
    using Json = MotionSensorsBridge::Json;

    static constexpr std::array<std::string_view, 4> kMethods{"motion-sensors.permission", "motion-sensors.requestPermission", "motion-sensors.watch", "motion-sensors.start"};

    explicit MotionSensorsPlugin(MotionSensorsBridge value);

    void handle(const HaylenPlatformNativeCallsCall& call);
    // Gives up the watch of a session whose call the app cancelled.
    void cancel(std::uint64_t call);

  private:
    void watch(std::uint64_t call, const Json& params);
    void start(std::uint64_t call, const Json& params);

    // The session of the parameters, a whole number from 1 that the Lua API counts, or nothing where they hold none.
    [[nodiscard]] static std::optional<std::int64_t> readSession(const Json& params);
    [[nodiscard]] static std::optional<double> readNumber(const Json& params, const char* key);
    [[nodiscard]] static std::vector<std::string> readNames(const Json& params, const char* key);

    MotionSensorsBridge bridge;
    MotionDevice device;
};

} // namespace motion_sensors_plugin
