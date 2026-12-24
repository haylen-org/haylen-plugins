#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "ShareRequest.hpp"
#include "ShareSheetBridge.hpp"

namespace share_sheet_plugin {

// The share of macOS: the sharing service picker of AppKit over the window of the app, as the Apple part shows it in the macOS app. The frame thread of the app is the main thread of AppKit, so the picker shows there. The files of a share are written into a folder of their own in the temporary folder, emptied before every share.
class MacosShare final {
  public:
    explicit MacosShare(ShareSheetBridge value);
    MacosShare(const MacosShare&) = delete;
    MacosShare& operator=(const MacosShare&) = delete;

    // Closes the picker that shows and uncovers the app.
    ~MacosShare();

    // Shows the picker over the anchor of the share, or over the middle of the window, on the frame thread.
    void show(std::uint64_t call, const HaylenPlatformNativeHandlesHandles& handles, ShareRequest request);

  private:
    // The share that shows, which the file `MacosShare.mm` keeps with its Objective-C objects.
    struct Showing;

    // Ends the share that shows once the person picked a service, or none, which uncovers the app and answers its call.
    void end(bool shared, const std::string& target);

    ShareSheetBridge bridge;
    std::unique_ptr<Showing> showing;
};

} // namespace share_sheet_plugin
