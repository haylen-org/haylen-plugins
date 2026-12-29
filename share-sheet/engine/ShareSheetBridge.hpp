#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include <nlohmann/json.hpp>

#include "ShareSheetReplies.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace share_sheet_plugin {

// The way back to the app, whose every method may run on any thread.
class ShareSheetBridge final {
  public:
    // The services of the engine that the engine part hands the bridge.
    struct Services {
        HaylenObject nativeHandles{};
        HaylenObject covers{};
    };

    ShareSheetBridge(std::shared_ptr<ShareSheetReplies> engine, const Services& value);

    // Answers `{shared, target}`, with the target only when the person shared and the system names where.
    void finish(std::uint64_t call, bool shared, std::string_view target) const;
    void fail(std::uint64_t call, std::string_view code, std::string_view message) const;

    // Whether the app has a window of its own, which a dedicated server and an embedded app never have.
    [[nodiscard]] bool hasOwnWindow() const;
    // The handles of the window of the app, whose `window` is 0 while no window is open.
    [[nodiscard]] HaylenPlatformNativeHandlesHandles getHandles() const;

    // Whether the app can be covered, which an embedded app cannot, since the window belongs to the app around it.
    [[nodiscard]] bool canCover() const;
    // Covers the app, which becomes inactive until the cover is released, as it does under a screen of the system. A failure of the engine throws with its sentence.
    [[nodiscard]] HaylenObject cover() const;
    static void release(HaylenObject cover);

  private:
    using Json = nlohmann::json;

    void resolve(std::uint64_t call, bool ok, const Json& value) const;

    std::shared_ptr<ShareSheetReplies> replies;
    Services services;
};

} // namespace share_sheet_plugin
