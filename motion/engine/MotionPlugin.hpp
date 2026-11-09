#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "MotionBridge.hpp"
#include "MotionDevice.hpp"

namespace motion {

// The desktop half of the Motion plugin on macOS, Windows and Linux, which answers the methods of the plugin and sends the readings of the sensors as the batched event `motion.reading`. Its handlers run on the frame thread, read the parameters that the Lua API of the plugin writes and hand the work to `MotionDevice`, which answers each call once, at once or later from any thread.
class MotionPlugin final {
  public:
    using Json = nlohmann::json;

    static constexpr std::array<std::string_view, 4> kMethods{"motion.permission", "motion.requestPermission", "motion.watch", "motion.start"};

    explicit MotionPlugin(MotionBridge value);

    void handle(const HaylenPlatformNativeCallsCall& call);
    // Gives up the watch of a session whose call the app cancelled.
    void cancel(std::uint64_t call);

    // The handle of the window of the app, which every call of the app reads on the frame thread for the threads of the sensors, or 0 while no window is open.
    [[nodiscard]] std::uint64_t getWindow() const;
    void succeed(std::uint64_t call, const Json& result) const;
    void fail(std::uint64_t call, std::string_view message, std::string_view code) const;
    void emit(std::string_view event, const Json& payload, MotionBridge::Delivery delivery) const;

  private:
    void watch(std::uint64_t call, const Json& params);
    void start(std::uint64_t call, const Json& params);

    // The session of the parameters, a whole number from 1 that the Lua API counts, or nothing where they hold none.
    [[nodiscard]] static std::optional<std::int64_t> readSession(const Json& params);
    [[nodiscard]] static std::optional<double> readNumber(const Json& params, const char* key);
    [[nodiscard]] static std::vector<std::string> readNames(const Json& params, const char* key);
    [[nodiscard]] static std::string write(const Json& value);

    MotionBridge bridge;
    std::atomic<std::uint64_t> window = 0;
    MotionDevice device;
};

} // namespace motion
