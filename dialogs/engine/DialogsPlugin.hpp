#pragma once

#include <cstdint>

#include "DialogsBridge.hpp"
#include "DialogsRequest.hpp"

namespace dialogs {

// The desktop half of the Dialogs plugin on macOS, Windows and Linux, which reads each request and hands it to the dialogs of the system, the sheets of AppKit on macOS, the dialogs of the shell on Windows and GTK 3 on Linux. Its handlers and cancels run on the frame thread.
class DialogsPlugin final {
  public:
    static constexpr const auto& kMethods = DialogsRequest::kMethods;

    explicit DialogsPlugin(DialogsBridge value);
    DialogsPlugin(const DialogsPlugin&) = delete;
    DialogsPlugin& operator=(const DialogsPlugin&) = delete;

    // The buffers of the call live until the handler returns, so the request copies the data of a save.
    void handle(const HaylenPlatformNativeCallsCall& call) const;
    void cancel(std::uint64_t call) const;

  private:
    DialogsBridge bridge;
};

} // namespace dialogs
