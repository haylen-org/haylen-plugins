#include "WebViewEvents.hpp"

#include <exception>
#include <string>
#include <utility>

#include "haylen/contract/c/HaylenPlatform.h"

namespace webview_plugin {

WebViewEvents::WebViewEvents(WebViewBridge log, HaylenCallback events) : bridge(std::move(log)), callback(events) {}

void WebViewEvents::send(std::string_view name, const nlohmann::json& data) const {
    const std::string text = data.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    report(HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_PLUGIN, name, text, {}, {});
}

void WebViewEvents::ready() const {
    report(HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_READY, {}, {}, {}, {});
}

void WebViewEvents::fail(std::string_view code, std::string_view message) const {
    report(HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_FAILED, {}, {}, code, message);
}

void WebViewEvents::focused() const {
    report(HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_FOCUSED, {}, {}, {}, {});
}

void WebViewEvents::blurred() const {
    report(HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_BLURRED, {}, {}, {}, {});
}

void WebViewEvents::focusLeft(bool forward) const {
    report(forward ? HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_FOCUS_NEXT : HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_KIND_FOCUS_PREVIOUS, {}, {}, {}, {});
}

void WebViewEvents::report(std::uint32_t kind, std::string_view name, std::string_view data, std::string_view code, std::string_view message) const {
    HaylenPlatformNativeViewsEvent event{};
    event.header.type = HAYLEN_PLATFORM_NATIVE_VIEWS_EVENT_TYPE;
    event.kind = kind;
    event.name = {name.data(), name.size()};
    event.data = {data.data(), data.size()};
    event.code = {code.data(), code.size()};
    event.message = {message.data(), message.size()};
    try {
        callback.invoke(event.header);
    } catch (const std::exception& failure) {
        bridge.logError(failure.what());
    }
}

} // namespace webview_plugin
