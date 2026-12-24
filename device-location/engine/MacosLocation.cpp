#include "MacosLocation.hpp"

#include <utility>

namespace device_location_plugin {

MacosLocation::MacosLocation(DeviceLocationBridge value) : bridge(std::move(value)) {}

// A reset and a stop have nothing to end, and every other method needs Core Location.
void MacosLocation::handle(const HaylenPlatformNativeCallsCall& call) const {
    const std::string_view method = DeviceLocationBridge::method(call);
    if (method == "device-location.reset" || method == "device-location.stop") {
        bridge.succeed(call.id, nullptr);
        return;
    }
    bridge.fail(call.id, kWithoutBundle, "unsupported");
}

void MacosLocation::cancel(std::uint64_t) const {}

} // namespace device_location_plugin
