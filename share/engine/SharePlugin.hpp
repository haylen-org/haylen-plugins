#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "ShareBridge.hpp"

namespace share {

// The desktop half of the Share plugin on macOS and Windows, which answers `share.share` with the share UI of the system over the window of the app: the sharing service picker of AppKit on macOS, and the share UI of `IDataTransferManagerInterop` on Windows. The handler runs on the frame thread.
class SharePlugin final {
  public:
    static constexpr std::array<std::string_view, 1> kMethods{"share.share"};

    explicit SharePlugin(ShareBridge value);
    SharePlugin(const SharePlugin&) = delete;
    SharePlugin& operator=(const SharePlugin&) = delete;

    void handle(const HaylenPlatformNativeCallsCall& call) const;
    // The share UI answers once the person shared or closed it, which no cancel of the app shortens.
    void cancel(std::uint64_t call) const;

  private:
    ShareBridge bridge;
};

} // namespace share
