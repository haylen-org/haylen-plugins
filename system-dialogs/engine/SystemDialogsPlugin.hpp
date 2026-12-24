#pragma once

#include <cstdint>

#include "DialogsRequest.hpp"
#include "SystemDialogsBridge.hpp"

#if defined(__APPLE__)
#include "MacosDialogs.hpp"
#elif defined(_WIN32)
#include "WindowsDialogs.hpp"
#else
#include "LinuxDialogs.hpp"
#endif

namespace system_dialogs_plugin {

// The desktop half of the System Dialogs plugin on macOS, Windows and Linux, which reads each request and hands it to the dialogs of the system, the sheets of AppKit on macOS, the dialogs of the shell on Windows and GTK 3 on Linux. Its handlers and cancels run on the frame thread, where it starts and ends with its engine, and its end closes the dialogs that show.
class SystemDialogsPlugin final {
  public:
    static constexpr const auto& kMethods = DialogsRequest::kMethods;

    explicit SystemDialogsPlugin(SystemDialogsBridge value);
    SystemDialogsPlugin(const SystemDialogsPlugin&) = delete;
    SystemDialogsPlugin& operator=(const SystemDialogsPlugin&) = delete;

    // The buffers of the call live until the handler returns, so the request copies the data of a save.
    void handle(const HaylenPlatformNativeCallsCall& call);
    void cancel(std::uint64_t call);

  private:
#if defined(__APPLE__)
    using DialogsSystem = MacosDialogs;
#elif defined(_WIN32)
    using DialogsSystem = WindowsDialogs;
#else
    using DialogsSystem = LinuxDialogs;
#endif

    SystemDialogsBridge bridge;
    DialogsSystem system;
};

} // namespace system_dialogs_plugin
