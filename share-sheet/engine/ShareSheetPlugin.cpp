#include "ShareSheetPlugin.hpp"

#include <span>
#include <utility>
#include <variant>

#include "ShareRequest.hpp"

namespace share_sheet_plugin {

ShareSheetPlugin::ShareSheetPlugin(ShareSheetBridge value) : bridge(std::move(value)), system(bridge) {}

void ShareSheetPlugin::handle(const HaylenPlatformNativeCallsCall& call) {
    if (!bridge.hasOwnWindow()) {
        bridge.fail(call.id, "unsupported", "An app without a window of its own, such as a dedicated server or an embedded app, shows no share sheet.");
        return;
    }
    if (!bridge.canCover()) {
        bridge.fail(call.id, "unsupported", "An embedded app shows no share sheet, since its window belongs to the app around it.");
        return;
    }

    const HaylenPlatformNativeHandlesHandles handles = bridge.getHandles();
    if (handles.window == 0) {
        bridge.fail(call.id, "noWindow", "The app has no window yet.");
        return;
    }

    const std::string_view params(call.params.data, call.params.size);
    std::variant<ShareRequest, ShareRequest::Failure> reading = ShareRequest::read(params, std::span(call.buffers, call.buffersCount));
    if (const auto* failure = std::get_if<ShareRequest::Failure>(&reading)) {
        bridge.fail(call.id, failure->code, failure->message);
        return;
    }
    system.show(call.id, handles, std::move(std::get<ShareRequest>(reading)));
}

void ShareSheetPlugin::cancel(std::uint64_t) const {}

} // namespace share_sheet_plugin
