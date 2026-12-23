#include "WebViewPlugin.hpp"

#include <optional>
#include <utility>

#include "WebViewFailure.hpp"

namespace webview {

const HaylenPlatformNativeViewMakerTable WebViewPlugin::kMakerTable{&WebViewPlugin::make};
const HaylenPlatformNativeViewContentTable WebViewPlugin::kContentTable{
    &WebViewPlugin::getWindow, &WebViewPlugin::getAccessible, &WebViewPlugin::setParams, &WebViewPlugin::setVisible, &WebViewPlugin::pointer, &WebViewPlugin::key, &WebViewPlugin::text, &WebViewPlugin::focus, &WebViewPlugin::release,
};

WebViewPlugin::WebViewPlugin(WebViewBridge value, HaylenObject handles) : bridge(std::move(value)), nativeHandles(handles) {}

// The engine hands JSON text, which the plugin reads without exceptions, and a refused call answers with its sentence and code.
void WebViewPlugin::handle(const HaylenPlatformNativeCallsCall& call) {
    std::string_view method(call.method.data, call.method.size);
    method.remove_prefix(method.find('.') + 1);
    const Json parsed = Json::parse(std::string_view(call.params.data, call.params.size), nullptr, false);
    const Json params = parsed.is_object() ? parsed : Json::object();

    try {
        const std::optional<Json> result = run(call.id, method, params, std::span(call.buffers, call.buffersCount));
        if (result) {
            bridge.resolve(call.id, true, write(*result));
        }
    } catch (const WebViewFailure& failure) {
        bridge.resolve(call.id, false, write({{"message", failure.what()}, {"code", failure.getCode()}}));
    }
}

void WebViewPlugin::cancel(std::uint64_t) const {}

std::optional<WebViewPlugin::Json> WebViewPlugin::run(std::uint64_t call, std::string_view method, const Json& params, std::span<const HaylenBytes> buffers) {
    if (method == "clearData") {
        const WebViewPage::Kinds kinds{.cookies = params.value("cookies", false), .cache = params.value("cache", false), .storage = params.value("storage", false)};
        // clang-format off
        WebViewPage::clearData(kinds, params.value("dataFolder", std::string()), appWindow(), [this, call](bool ok, const std::string& text) {
            resolve(call, ok, ok ? Json(true) : Json{{"message", text}, {"code", "failed"}});
        });
        // clang-format on
        return std::nullopt;
    }
    if (method == "respond") {
        const auto found = contents.find(params.value("view", std::uint64_t{0}));
        if (found != contents.end()) {
            found->second->page->respond(params.value("request", 0), params.value("status", 404), params.value("type", std::string("application/octet-stream")), readBytes(params.value("bytes", Json()), buffers));
        }
        return true;
    }

    WebViewPage& target = page(params);
    if (method == "evaluate") {
        // clang-format off
        target.evaluate(params.value("script", std::string()), [this, call](bool ok, const std::string& text) {
            resolve(call, ok, ok ? Json{{"result", text}} : Json{{"message", "The script failed in the page: " + text}, {"code", "scriptFailed"}});
        });
        // clang-format on
        return std::nullopt;
    }
    if (method == "load") {
        target.load(params.value("page", Json{{"url", "about:blank"}}));
    } else if (method == "back") {
        target.goBack();
    } else if (method == "forward") {
        target.goForward();
    } else if (method == "reload") {
        target.reload();
    } else if (method == "stopLoading") {
        target.stopLoading();
    } else if (method == "post") {
        target.post(params.value("text", std::string("null")));
    }
    return true;
}

WebViewPage& WebViewPlugin::page(const Json& params) const {
    const std::uint64_t view = params.value("view", std::uint64_t{0});
    const auto found = contents.find(view);
    if (found == contents.end()) {
        throw WebViewFailure("The web view " + std::to_string(view) + " shows no page, since its node left its GUI.", "unavailable");
    }
    return *found->second->page;
}

// The window of the app, the parent of what WebView2 needs to clear the data of the pages while no view shows.
std::uint64_t WebViewPlugin::appWindow() const {
    HaylenPlatformNativeHandlesHandles handles{};
    handles.header.type = HAYLEN_PLATFORM_NATIVE_HANDLES_HANDLES_TYPE;
    static_cast<const HaylenPlatformNativeHandlesTable*>(nativeHandles.table)->get(nativeHandles.self, &handles);
    return handles.window;
}

void WebViewPlugin::resolve(std::uint64_t call, bool ok, const Json& value) const {
    bridge.resolve(call, ok, write(value));
}

// Makes the page of a node in a child window of the window of the app. A view of the `stream` mode has no child window, which the desktops need for the web views of their systems.
HaylenResult WebViewPlugin::make(void* self, const HaylenPlatformNativeViewMakerRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error) {
    auto* plugin = static_cast<WebViewPlugin*>(self);
    auto owned = std::make_unique<WebViewEvents>(plugin->bridge, events);
    if (request->mode != HAYLEN_PLATFORM_NATIVE_VIEWS_MODE_LAYERED || request->parent == 0) {
        return refuse(error, "A web view of a desktop shows only in the \"layered\" mode, in a window of its own inside the window of the app.");
    }

    const Json params = Json::parse(std::string_view(request->params.data, request->params.size), nullptr, false);
    auto content = std::make_unique<Content>(Content{.plugin = plugin, .id = request->id, .page = nullptr});
    try {
        content->page = std::make_unique<WebViewPage>(request->id, WebViewSettings(params.is_object() ? params : Json::object()), request->parent, std::move(owned));
    } catch (const WebViewFailure& failure) {
        return refuse(error, failure.what());
    }
    *result = {&kContentTable, content.get()};
    plugin->contents[request->id] = std::move(content);
    return HAYLEN_RESULT_OK;
}

std::uint64_t WebViewPlugin::getWindow(void* self) {
    return static_cast<Content*>(self)->page->getWindow();
}

HaylenString WebViewPlugin::getAccessible(void* self) {
    auto* content = static_cast<Content*>(self);
    content->plugin->accessible = content->page->getAccessible();
    return {content->plugin->accessible.data(), content->plugin->accessible.size()};
}

void WebViewPlugin::setParams(void* self, HaylenString params) {
    const Json parsed = Json::parse(std::string_view(params.data, params.size), nullptr, false);
    static_cast<Content*>(self)->page->setParams(WebViewSettings(parsed.is_object() ? parsed : Json::object()));
}

void WebViewPlugin::setVisible(void* self, bool visible) {
    static_cast<Content*>(self)->page->setVisible(visible);
}

HaylenResult WebViewPlugin::pointer(void*, const HaylenPlatformNativeViewPointer*, HaylenError* error) {
    return refuse(error, "A web view of a desktop takes the pointer in its own window.");
}

HaylenResult WebViewPlugin::key(void*, const HaylenPlatformNativeViewKey*, HaylenError* error) {
    return refuse(error, "A web view of a desktop takes the keys in its own window.");
}

void WebViewPlugin::text(void*, HaylenString) {}

void WebViewPlugin::focus(void* self, std::uint32_t entry) {
    static_cast<Content*>(self)->page->focus(entry == HAYLEN_PLATFORM_NATIVE_VIEW_FOCUS_ENTRY_LAST);
}

// Ends the page with its content, which the map of the plugin owns.
void WebViewPlugin::release(void* self) {
    const auto* content = static_cast<const Content*>(self);
    content->plugin->contents.erase(content->id);
}

HaylenResult WebViewPlugin::refuse(HaylenError* error, std::string_view message) {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, {message.data(), message.size()}, {"unsupported", 11});
    }
    return HAYLEN_RESULT_UNSUPPORTED;
}

std::vector<std::byte> WebViewPlugin::readBytes(const Json& value, std::span<const HaylenBytes> buffers) {
    const auto index = value.is_object() ? value.find("$bytes") : value.end();
    if (index == value.end() || !index->is_number_unsigned() || index->get<std::size_t>() >= buffers.size()) {
        return {};
    }

    const HaylenBytes& buffer = buffers[index->get<std::size_t>()];
    const auto* bytes = static_cast<const std::byte*>(buffer.data);
    return {bytes, bytes + buffer.size};
}

std::string WebViewPlugin::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

} // namespace webview
