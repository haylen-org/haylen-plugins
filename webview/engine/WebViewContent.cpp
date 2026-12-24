#include "WebViewContent.hpp"

#include <string_view>
#include <utility>

#include <nlohmann/json.hpp>

namespace webview_plugin {

const HaylenPlatformNativeViewContentTable WebViewContent::kTable{
    &WebViewContent::getWindow, &WebViewContent::getAccessible, &WebViewContent::setParams, &WebViewContent::setVisible, &WebViewContent::pointer, &WebViewContent::key, &WebViewContent::text, &WebViewContent::focus, &WebViewContent::release,
};

HaylenObject WebViewContent::open(const HaylenPlatformNativeViewMakerRequest& request, std::unique_ptr<WebViewEvents> events, std::shared_ptr<Pages> pages) {
    std::unique_ptr<WebViewContent> content(new WebViewContent(request, std::move(events), std::move(pages)));
    return {&kTable, content.release()};
}

WebViewContent::WebViewContent(const HaylenPlatformNativeViewMakerRequest& request, std::unique_ptr<WebViewEvents> events, std::shared_ptr<Pages> value) : id(request.id), page(request.id, read(request.params), request.parent, std::move(events)), pages(std::move(value)) {
    pages->insert_or_assign(id, &page);
}

WebViewContent::~WebViewContent() {
    pages->erase(id);
}

WebViewSettings WebViewContent::read(HaylenString params) {
    const nlohmann::json parsed = nlohmann::json::parse(std::string_view(params.data, params.size), nullptr, false);
    return WebViewSettings(parsed.is_object() ? parsed : nlohmann::json::object());
}

std::uint64_t WebViewContent::getWindow(void* self) {
    return static_cast<const WebViewContent*>(self)->page.getWindow();
}

HaylenString WebViewContent::getAccessible(void* self) {
    auto* content = static_cast<WebViewContent*>(self);
    content->accessible = content->page.getAccessible();
    return {content->accessible.data(), content->accessible.size()};
}

void WebViewContent::setParams(void* self, HaylenString params) {
    static_cast<WebViewContent*>(self)->page.setParams(read(params));
}

void WebViewContent::setVisible(void* self, bool visible) {
    static_cast<WebViewContent*>(self)->page.setVisible(visible);
}

HaylenResult WebViewContent::pointer(void*, const HaylenPlatformNativeViewPointer*, HaylenError* error) {
    return refuse(error, "A web view of a desktop takes the pointer in its own window.");
}

HaylenResult WebViewContent::key(void*, const HaylenPlatformNativeViewKey*, HaylenError* error) {
    return refuse(error, "A web view of a desktop takes the keys in its own window.");
}

void WebViewContent::text(void*, HaylenString) {}

void WebViewContent::focus(void* self, std::uint32_t entry) {
    static_cast<WebViewContent*>(self)->page.focus(entry == HAYLEN_PLATFORM_NATIVE_VIEW_FOCUS_ENTRY_LAST);
}

void WebViewContent::release(void* self) {
    const std::unique_ptr<WebViewContent> content(static_cast<WebViewContent*>(self));
}

HaylenResult WebViewContent::refuse(HaylenError* error, std::string_view message) {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, {message.data(), message.size()}, {"unsupported", 11});
    }
    return HAYLEN_RESULT_UNSUPPORTED;
}

} // namespace webview_plugin
