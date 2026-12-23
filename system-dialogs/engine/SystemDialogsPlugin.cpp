#include "SystemDialogsPlugin.hpp"

#include <exception>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "DialogsAnswer.hpp"

#if defined(__APPLE__)
#include "MacosDialogs.hpp"
#elif defined(_WIN32)
#include "WindowsDialogs.hpp"
#else
#include "LinuxDialogs.hpp"
#endif

namespace system_dialogs {

#if defined(__APPLE__)
using DialogsSystem = MacosDialogs;
#elif defined(_WIN32)
using DialogsSystem = WindowsDialogs;
#else
using DialogsSystem = LinuxDialogs;
#endif

// The answers and the dialogs of the system keep the bridge of the plugin, which lives as long as the process.
SystemDialogsPlugin::SystemDialogsPlugin(SystemDialogsBridge value) : bridge(std::move(value)) {
    DialogsAnswer::use(bridge);
    DialogsSystem::use(bridge);
}

void SystemDialogsPlugin::handle(const HaylenPlatformNativeCallsCall& call) const {
    const std::string_view method(call.method.data, call.method.size);
    const std::string_view params(call.params.data, call.params.size);
    try {
        DialogsSystem::show(call.id, DialogsRequest::read(method, params, std::span(call.buffers, call.buffersCount)));
    } catch (const std::exception& error) {
        DialogsAnswer::fail(call.id, "failed", std::string("The dialog could not be shown: ") + error.what());
    }
}

void SystemDialogsPlugin::cancel(std::uint64_t call) const {
    DialogsSystem::cancel(call);
}

} // namespace system_dialogs
