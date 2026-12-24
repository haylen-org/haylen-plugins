#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "MotionSensorsReplies.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace motion_sensors_plugin {

// The way back to the app through the replies of the engine that the part joined, from any thread, until that engine stops.
class MotionSensorsBridge final {
  public:
    using Json = nlohmann::json;

    // The services of the process that the engine part hands the bridge once.
    struct Services {
        HaylenObject nativeHandles{};
    };

    MotionSensorsBridge(std::shared_ptr<MotionSensorsReplies> engine, const Services& value);

    // Answer a call of the app once.
    void succeed(std::uint64_t call, const Json& result) const;
    void fail(std::uint64_t call, std::string_view message, std::string_view code) const;
    // Sends an event that the app hears in the one list of its name in each frame.
    void emit(std::string_view event, const Json& payload) const;
    // The handles of the window of the app, whose `window` is 0 while no window is open.
    [[nodiscard]] HaylenPlatformNativeHandlesHandles getHandles() const;

  private:
    void resolve(std::uint64_t call, bool ok, const Json& value) const;
    [[nodiscard]] static std::string write(const Json& value);
    [[nodiscard]] static HaylenString text(std::string_view value);

    std::shared_ptr<MotionSensorsReplies> replies;
    Services services;
};

} // namespace motion_sensors_plugin
