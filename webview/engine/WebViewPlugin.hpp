#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "WebViewBridge.hpp"
#include "WebViewPage.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace webview {

// The desktop half of the Web View plugin, which makes the view `page` of every `nativeView` node that names it and answers the methods of the plugin on the frame thread for the view that each call names in `view`.
class WebViewPlugin final {
  public:
    using Json = nlohmann::json;

    static constexpr std::array<std::string_view, 9> kMethods{
        "webview.load", "webview.back", "webview.forward", "webview.reload", "webview.stopLoading", "webview.post", "webview.evaluate", "webview.respond", "webview.clearData",
    };
    static const HaylenPlatformNativeViewMakerTable kMakerTable;

    WebViewPlugin(WebViewBridge value, HaylenObject handles);

    void handle(const HaylenPlatformNativeCallsCall& call);
    // Every method answers before a cancel of the app matters, and a script that runs in a page cannot stop.
    void cancel(std::uint64_t call) const;

  private:
    // The content of one view, which the platform drives through `kContentTable` until it releases it.
    struct Content {
        WebViewPlugin* plugin = nullptr;
        std::uint64_t id = 0;
        std::unique_ptr<WebViewPage> page;
    };

    static const HaylenPlatformNativeViewContentTable kContentTable;

    static HaylenResult make(void* self, const HaylenPlatformNativeViewMakerRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error);
    static std::uint64_t getWindow(void* self);
    static HaylenString getAccessible(void* self);
    static void setParams(void* self, HaylenString params);
    static void setVisible(void* self, bool visible);
    static HaylenResult pointer(void* self, const HaylenPlatformNativeViewPointer* pointer, HaylenError* error);
    static HaylenResult key(void* self, const HaylenPlatformNativeViewKey* key, HaylenError* error);
    static void text(void* self, HaylenString text);
    static void focus(void* self, std::uint32_t entry);
    static void release(void* self);
    static HaylenResult refuse(HaylenError* error, std::string_view message);

    // Answers a method, named without the id of the plugin, with its result at once, or returns nothing for a method that answers later through `resolve`.
    [[nodiscard]] std::optional<Json> run(std::uint64_t call, std::string_view method, const Json& params, std::span<const HaylenBytes> buffers);
    [[nodiscard]] WebViewPage& page(const Json& params) const;
    [[nodiscard]] std::uint64_t appWindow() const;
    void resolve(std::uint64_t call, bool ok, const Json& value) const;

    // The bytes of the buffer of the call that `{"$bytes": N}` names, or none for any other value.
    [[nodiscard]] static std::vector<std::byte> readBytes(const Json& value, std::span<const HaylenBytes> buffers);
    [[nodiscard]] static std::string write(const Json& value);

    WebViewBridge bridge;
    HaylenObject nativeHandles;
    std::map<std::uint64_t, std::unique_ptr<Content>> contents;
    // The text of the accessible root of each view, which stays valid while the platform reads it.
    std::string accessible;
};

} // namespace webview
