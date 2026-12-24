#pragma once

#include <windows.h>

#include <winrt/Windows.Foundation.h>

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ShareRequest.hpp"
#include "ShareSheetBridge.hpp"

namespace share_sheet_plugin {

// The share that shows, which ends once, from the thread that hears of it first: the person shared or closed the share UI, the share failed, or the plugin ended. The events of Windows hold it weakly, since one may still come after the plugin ended.
class WindowsShareSession final {
  public:
    // What the share UI hands the app that the person picks.
    struct Content {
        std::wstring title;
        std::optional<std::wstring> text;
        std::optional<winrt::Windows::Foundation::Uri> url;
        std::vector<ShareRequest::File> files;
    };

    struct Showing {
        std::uint64_t call = 0;
        Content content;
    };

    explicit WindowsShareSession(ShareSheetBridge value);

    [[nodiscard]] bool isShowing() const;
    [[nodiscard]] std::optional<Showing> getShowing() const;

    // Keeps the share and covers the app until it ends, on the frame thread.
    void begin(Showing value);

    // The app that the person picked, which the answer names.
    void setTarget(std::string value);

    // Answers the call with whether the person shared and where, the app that the person picked or the identity of the target that Windows reports.
    void finish(std::uint64_t call, bool shared, std::string_view reported);
    void fail(std::uint64_t call, std::string_view message);

    // Ends the share that shows without an answer.
    void close();

  private:
    void end();

    ShareSheetBridge bridge;
    mutable std::mutex mutex;
    std::optional<Showing> showing;
    std::string target;
    HaylenObject cover{};
};

} // namespace share_sheet_plugin
