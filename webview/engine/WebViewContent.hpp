#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>

#include "WebViewBridge.hpp"
#include "WebViewPage.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace webview_plugin {

// The content of one view, which the platform drives through the contract and releases with the node of the view. The platform may release a view after the engine part of its engine ended, so the content owns its page and shares the pages of its engine.
class WebViewContent final {
  public:
    // The pages of the views of one engine by the numbers of their views.
    using Pages = std::map<std::uint64_t, WebViewPage*>;

    // Makes the page of a view in a child window of the window of the app, and throws a `WebViewFailure` where the system shows none.
    [[nodiscard]] static HaylenObject open(const HaylenPlatformNativeViewMakerRequest& request, std::unique_ptr<WebViewEvents> events, std::shared_ptr<Pages> pages);

    WebViewContent(const WebViewContent&) = delete;
    WebViewContent& operator=(const WebViewContent&) = delete;
    ~WebViewContent();

  private:
    static const HaylenPlatformNativeViewContentTable kTable;

    WebViewContent(const HaylenPlatformNativeViewMakerRequest& request, std::unique_ptr<WebViewEvents> events, std::shared_ptr<Pages> value);

    [[nodiscard]] static WebViewSettings read(HaylenString params);
    static std::uint64_t getWindow(void* self);
    static HaylenString getAccessible(void* self);
    static HaylenResult setParams(void* self, HaylenString params, HaylenError* error);
    static void setVisible(void* self, bool visible);
    static HaylenResult pointer(void* self, const HaylenPlatformNativeViewPointer* pointer, HaylenError* error);
    static HaylenResult key(void* self, const HaylenPlatformNativeViewKey* key, HaylenError* error);
    static void text(void* self, HaylenString text);
    static void focus(void* self, std::uint32_t entry);
    static void release(void* self);
    static HaylenResult refuse(HaylenError* error, std::string_view message);
    static void write(HaylenError* error, std::string_view message, std::string_view code);

    std::uint64_t id;
    WebViewPage page;
    std::shared_ptr<Pages> pages;
    // The text of the accessible root of the view, which stays valid while the platform reads it.
    std::string accessible;
};

} // namespace webview_plugin
