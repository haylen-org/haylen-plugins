#include "MacosLocation.hpp"

#include <utility>

namespace location {

MacosLocation::MacosLocation(LocationBridge value) : bridge(std::move(value)) {}

// A reset and a stop have nothing to end, and every other method needs Core Location.
void MacosLocation::handle(const HaylenPlatformNativeCallsCall& call) const {
    const std::string_view method = LocationBridge::method(call);
    if (method == "location.reset" || method == "location.stop") {
        bridge.succeed(call.id, nullptr);
        return;
    }
    bridge.fail(call.id, kWithoutBundle, "unsupported");
}

void MacosLocation::cancel(std::uint64_t) const {}

} // namespace location
