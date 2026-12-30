#include "WebViewPlugin.hpp"

#include <exception>
#include <utility>

#include "WebViewFailure.hpp"

namespace webview_plugin {

const HaylenPlatformNativeViewMakerTable WebViewPlugin::kMakerTable{&WebViewPlugin::make};

WebViewPlugin::WebViewPlugin(WebViewBridge value, HaylenObject handles, bool views) : bridge(std::move(value)), nativeHandles(handles), makesViews(views), pages(std::make_shared<WebViewContent::Pages>()) {}

// The engine hands JSON text, which the plugin reads without exceptions, and a refused call answers with its sentence and code.
void WebViewPlugin::handle(const HaylenPlatformNativeCallsCall& call) {
    std::string_view method(call.method.data, call.method.size);
    method.remove_prefix(method.find('.') + 1);
    const Json parsed = Json::parse(std::string_view(call.params.data, call.params.size), nullptr, false);
    const Json params = parsed.is_object() ? parsed : Json::object();

    try {
        const std::optional<Json> result = run(call.id, method, params, std::span(call.buffers, call.buffersCount));
        if (result) {
            bridge.succeed(call.id, *result);
        }
    } catch (const WebViewFailure& failure) {
        bridge.fail(call.id, failure.what(), failure.getCode(), failure.getData());
    }
}

void WebViewPlugin::cancel(std::uint64_t) const {}

std::optional<WebViewPlugin::Json> WebViewPlugin::run(std::uint64_t call, std::string_view method, const Json& params, std::span<const HaylenBytes> buffers) {
    if (!makesViews || nativeHandles.table == nullptr) {
        throw WebViewFailure("An app without a window of its own, such as a dedicated server or an embedded app, shows no web view.", "unsupported");
    }
    if (method == "clearData") {
        const WebViewPage::Kinds kinds{.cookies = params.value("cookies", false), .cache = params.value("cache", false), .storage = params.value("storage", false)};
        // clang-format off
        WebViewPage::clearData(kinds, params.value("dataFolder", std::string()), getAppWindow(), [target = bridge, call](bool ok, const std::string& text) {
            if (ok) {
                target.succeed(call, true);
                return;
            }
            target.fail(call, text, "failed");
        });
        // clang-format on
        return std::nullopt;
    }
    if (method == "respond") {
        const auto found = pages->find(params.value("view", std::uint64_t{0}));
        if (found != pages->end()) {
            found->second->respond(params.value("request", 0), params.value("status", 404), params.value("type", std::string("application/octet-stream")), readBytes(params.value("bytes", Json()), buffers));
        }
        return true;
    }

    WebViewPage& page = getPage(params);
    if (method == "evaluate") {
        // clang-format off
        page.evaluate(params.value("script", std::string()), [target = bridge, call](bool ok, const std::string& text) {
            if (ok) {
                target.succeed(call, {{"result", text}});
                return;
            }
            target.fail(call, "The script failed in the page: " + text, "scriptFailed");
        });
        // clang-format on
        return std::nullopt;
    }
    if (method == "load") {
        page.load(params.value("page", Json{{"url", "about:blank"}}));
    } else if (method == "back") {
        page.goBack();
    } else if (method == "forward") {
        page.goForward();
    } else if (method == "reload") {
        page.reload();
    } else if (method == "stopLoading") {
        page.stopLoading();
    } else if (method == "post") {
        page.post(params.value("text", std::string("null")));
    }
    return true;
}

WebViewPage& WebViewPlugin::getPage(const Json& params) const {
    const std::uint64_t view = params.value("view", std::uint64_t{0});
    const auto found = pages->find(view);
    if (found == pages->end()) {
        throw WebViewFailure("The web view " + std::to_string(view) + " shows no page, since its node left its GUI.", "unavailable");
    }
    return *found->second;
}

// The window of the app, the parent of what WebView2 needs to clear the data of the pages while no view shows.
std::uint64_t WebViewPlugin::getAppWindow() const {
    HaylenPlatformNativeHandlesHandles handles{};
    handles.header.type = HAYLEN_PLATFORM_NATIVE_HANDLES_HANDLES_TYPE;
    if (nativeHandles.table != nullptr) {
        static_cast<const HaylenPlatformNativeHandlesTable*>(nativeHandles.table)->get(nativeHandles.self, &handles);
    }

    return handles.window;
}

// A view of the `stream` mode has no child window, which the desktops need for the web views of their systems.
HaylenResult WebViewPlugin::make(void* self, const HaylenPlatformNativeViewMakerRequest* request, HaylenCallback events, HaylenObject* result, HaylenError* error) {
    const auto* plugin = static_cast<const WebViewPlugin*>(self);
    auto owned = std::make_unique<WebViewEvents>(plugin->bridge, events);
    if (request->mode != HAYLEN_PLATFORM_NATIVE_VIEWS_MODE_LAYERED || request->parent == 0) {
        return refuse(error, "A web view of a desktop shows only in the \"layered\" mode, in a window of its own inside the window of the app.");
    }

    try {
        *result = WebViewContent::open(*request, std::move(owned), plugin->pages);
        return HAYLEN_RESULT_OK;
    } catch (const std::exception& failure) {
        return refuse(error, failure.what());
    }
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

} // namespace webview_plugin
