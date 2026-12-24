#include "WindowsDialogs.hpp"

#include <utility>

namespace system_dialogs_plugin {

WindowsDialogs::WindowsDialogs(SystemDialogsBridge value) : loop(std::make_shared<WindowsDialogLoop>(std::move(value))) {}

WindowsDialogs::~WindowsDialogs() {
    loop->end();
}

void WindowsDialogs::show(std::uint64_t call, DialogsRequest request) {
    loop->show(call, std::move(request));
}

void WindowsDialogs::cancel(std::uint64_t call) {
    loop->cancel(call);
}

} // namespace system_dialogs_plugin
