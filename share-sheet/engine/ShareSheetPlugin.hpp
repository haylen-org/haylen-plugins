#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "ShareSheetBridge.hpp"

#if defined(__APPLE__)
#include "MacosShare.hpp"
#else
#include "WindowsShare.hpp"
#endif

namespace share_sheet_plugin {

// The desktop half of the Share Sheet plugin on macOS and Windows, which answers `share-sheet.share` with the share UI of the system over the window of the app: the sharing service picker of AppKit on macOS, and the share UI of `IDataTransferManagerInterop` on Windows. The handler runs on the frame thread, where the plugin starts and ends with its engine.
class ShareSheetPlugin final {
  public:
    static constexpr std::array<std::string_view, 1> kMethods{"share-sheet.share"};

    explicit ShareSheetPlugin(ShareSheetBridge value);
    ShareSheetPlugin(const ShareSheetPlugin&) = delete;
    ShareSheetPlugin& operator=(const ShareSheetPlugin&) = delete;

    void handle(const HaylenPlatformNativeCallsCall& call);
    // The share UI answers once the person shared or closed it, which no cancel of the app shortens.
    void cancel(std::uint64_t call) const;

  private:
#if defined(__APPLE__)
    using ShareSystem = MacosShare;
#else
    using ShareSystem = WindowsShare;
#endif

    ShareSheetBridge bridge;
    ShareSystem system;
};

} // namespace share_sheet_plugin
