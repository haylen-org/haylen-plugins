#include "ShareSheetPlugin.hpp"

#include <span>
#include <utility>
#include <variant>

#include "ShareAnswer.hpp"
#include "ShareRequest.hpp"

#if defined(__APPLE__)
#include "MacosShare.hpp"
#else
#include "WindowsShare.hpp"
#endif

namespace share_sheet {

#if defined(__APPLE__)
using ShareSystem = MacosShare;
#else
using ShareSystem = WindowsShare;
#endif

// The answers and the share UI of the system keep the bridge of the plugin, which lives as long as the process.
ShareSheetPlugin::ShareSheetPlugin(ShareSheetBridge value) : bridge(std::move(value)) {
    ShareAnswer::use(bridge);
    ShareSystem::use(bridge);
}

void ShareSheetPlugin::handle(const HaylenPlatformNativeCallsCall& call) const {
    const HaylenPlatformNativeHandlesHandles handles = bridge.getHandles();
    if (handles.window == 0) {
        ShareAnswer::fail(call.id, "noWindow", "The app has no window yet.");
        return;
    }

    const std::string_view params(call.params.data, call.params.size);
    std::variant<ShareRequest, ShareRequest::Failure> reading = ShareRequest::read(params, std::span(call.buffers, call.buffersCount));
    if (const auto* failure = std::get_if<ShareRequest::Failure>(&reading)) {
        ShareAnswer::fail(call.id, failure->code, failure->message);
        return;
    }
    ShareSystem::show(call.id, handles, std::move(std::get<ShareRequest>(reading)));
}

void ShareSheetPlugin::cancel(std::uint64_t) const {}

} // namespace share_sheet
