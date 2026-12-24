#pragma once

#include <cstdint>
#include <memory>

#include "DialogsRequest.hpp"
#include "SystemDialogsBridge.hpp"
#include "WindowsDialogLoop.hpp"

namespace system_dialogs_plugin {

// The dialogs of Windows, which a thread of the plugin shows one after the other. The thread starts with the first dialog and ends once the dialog that shows closed after the end of the plugin.
class WindowsDialogs final {
  public:
    explicit WindowsDialogs(SystemDialogsBridge value);
    WindowsDialogs(const WindowsDialogs&) = delete;
    WindowsDialogs& operator=(const WindowsDialogs&) = delete;
    ~WindowsDialogs();

    // Called on the frame thread.
    void show(std::uint64_t call, DialogsRequest request);

    // Closes a dialog that the app gave up, or forgets it while it still waits for its turn.
    void cancel(std::uint64_t call);

  private:
    std::shared_ptr<WindowsDialogLoop> loop;
};

} // namespace system_dialogs_plugin
