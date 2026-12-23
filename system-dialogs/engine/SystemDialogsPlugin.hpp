#pragma once

#include <cstdint>

#include "DialogsRequest.hpp"
#include "SystemDialogsBridge.hpp"

namespace system_dialogs {

// The desktop half of the System Dialogs plugin on macOS, Windows and Linux, which reads each request and hands it to the dialogs of the system, the sheets of AppKit on macOS, the dialogs of the shell on Windows and GTK 3 on Linux. Its handlers and cancels run on the frame thread.
class SystemDialogsPlugin final {
  public:
    static constexpr const auto& kMethods = DialogsRequest::kMethods;

    explicit SystemDialogsPlugin(SystemDialogsBridge value);
    SystemDialogsPlugin(const SystemDialogsPlugin&) = delete;
    SystemDialogsPlugin& operator=(const SystemDialogsPlugin&) = delete;

    // The buffers of the call live until the handler returns, so the request copies the data of a save.
    void handle(const HaylenPlatformNativeCallsCall& call) const;
    void cancel(std::uint64_t call) const;

  private:
    SystemDialogsBridge bridge;
};

} // namespace system_dialogs
