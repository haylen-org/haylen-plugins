#include "SystemDialogsPlugin.hpp"

#include <exception>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace system_dialogs_plugin {

SystemDialogsPlugin::SystemDialogsPlugin(SystemDialogsBridge value) : bridge(std::move(value)), system(bridge) {}

void SystemDialogsPlugin::handle(const HaylenPlatformNativeCallsCall& call) {
    if (!bridge.hasOwnWindow()) {
        bridge.fail(call.id, "unsupported", "An app without a window of its own, such as a dedicated server or an embedded app, shows no dialogs.");
        return;
    }

    const std::string_view method(call.method.data, call.method.size);
    const std::string_view params(call.params.data, call.params.size);
    try {
        system.show(call.id, DialogsRequest::read(method, params, std::span(call.buffers, call.buffersCount)));
    } catch (const std::exception& error) {
        bridge.fail(call.id, "failed", std::string("The dialog could not be shown: ") + error.what());
    }
}

void SystemDialogsPlugin::cancel(std::uint64_t call) {
    system.cancel(call);
}

} // namespace system_dialogs_plugin
