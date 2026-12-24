#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "WebViewBridge.hpp"
#include "WebViewContent.hpp"
#include "WebViewPage.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace webview_plugin {

// The desktop half of the Web View plugin for one engine, which makes the view `page` of every `nativeView` node that names it and answers the methods of the plugin on the frame thread for the view that each call names in `view`.
class WebViewPlugin final {
  public:
    using Json = nlohmann::json;

    static constexpr std::array<std::string_view, 9> kMethods{
        "webview.load", "webview.back", "webview.forward", "webview.reload", "webview.stopLoading", "webview.post", "webview.evaluate", "webview.respond", "webview.clearData",
    };
    static const HaylenPlatformNativeViewMakerTable kMakerTable;

    // The plugin of an engine that shows no native view, such as that of an embedded app, refuses every method.
    WebViewPlugin(WebViewBridge value, HaylenObject handles, bool views);

    void handle(const HaylenPlatformNativeCallsCall& call);
    // Every method answers before a cancel of the app matters, and a script that runs in a page cannot stop.
    void cancel(std::uint64_t call) const;

  private:
    static HaylenResult make(void* self, const HaylenPlatformNativeViewMakerRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error);
    static HaylenResult refuse(HaylenError* error, std::string_view message);

    // Answers a method, named without the id of the plugin, with its result at once, or returns nothing for a method that answers later through the bridge.
    [[nodiscard]] std::optional<Json> run(std::uint64_t call, std::string_view method, const Json& params, std::span<const HaylenBytes> buffers);
    [[nodiscard]] WebViewPage& getPage(const Json& params) const;
    [[nodiscard]] std::uint64_t getAppWindow() const;

    // The bytes of the buffer of the call that `{"$bytes": N}` names, or none for any other value.
    [[nodiscard]] static std::vector<std::byte> readBytes(const Json& value, std::span<const HaylenBytes> buffers);

    WebViewBridge bridge;
    HaylenObject nativeHandles;
    bool makesViews;
    std::shared_ptr<WebViewContent::Pages> pages;
};

} // namespace webview_plugin
