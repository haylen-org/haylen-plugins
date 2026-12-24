#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

#include "WebViewPlugin.hpp"
#include "WebViewReplies.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace webview_plugin {

// The engine part of the Web View plugin, which joins every engine of the app through the plugin contract on Windows and Linux. It adds the maker of the view `page` to `haylen.platform.NativeViewMakers` and the handlers of the methods of the plugin. Each engine, that of an embedded app included, has a plugin of its own, which starts and ends with it and answers that engine alone.
class WebViewEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static constexpr std::string_view kId = "webview";
    static const HaylenPlatformBridgeHandlerTable kHandlerTable;

    static HaylenString text(std::string_view value);
    static HaylenResult fail(HaylenError* error, std::string_view message);
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static void release(void* self);
    static HaylenResult call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    static void cancel(void* self, std::uint64_t id);

    // Tells whether a native part of the plugin in the language of the platform answers its calls.
    [[nodiscard]] bool hasPlatformPart() const;
    HaylenResult addHandlers(HaylenError* error);

    HaylenObject lifetimes{};
    HaylenObject handlers{};
    HaylenObject nativeReplies{};
    HaylenObject log{};
    HaylenObject nativeHandles{};
    HaylenObject makers{};
    HaylenObject calls{};
    std::array<HaylenServiceRequirement, 7> requirements{};
    HaylenOwner owner = 0;
    std::shared_ptr<WebViewReplies> replies;
    std::unique_ptr<WebViewPlugin> plugin;
};

} // namespace webview_plugin
