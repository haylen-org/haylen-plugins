#include "WebViewEngine.hpp"

#include <algorithm>
#include <exception>
#include <span>
#include <utility>

#include "haylen/contract/c/HaylenCore.h"

// The entry of the plugin, which the generated project of the app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_webview(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static_cast<void>(kernel);
    return webview::WebViewEngine::define(definition);
}

namespace webview {

WebViewEngine WebViewEngine::instance;
const HaylenPlatformBridgeHandlerTable WebViewEngine::kHandlerTable{&WebViewEngine::call, &WebViewEngine::cancel};

// The native calls of the platform are optional, since only a platform with native parts in a language of its own has them.
HaylenResult WebViewEngine::define(HaylenPluginDefinition* definition) {
    const std::array<std::pair<const char*, HaylenObject*>, 7> services{{
        {HAYLEN_CORE_LIFETIMES_SERVICE, &instance.lifetimes},
        {HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE, &instance.handlers},
        {HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE, &instance.services.replies},
        {HAYLEN_CORE_LOG_SERVICE, &instance.services.log},
        {HAYLEN_PLATFORM_NATIVE_VIEW_MAKERS_SERVICE, &instance.makers},
        {HAYLEN_PLATFORM_NATIVE_HANDLES_SERVICE, &instance.nativeHandles},
        {HAYLEN_PLATFORM_NATIVE_CALLS_SERVICE, &instance.calls},
    }};
    for (std::size_t index = 0; index < services.size(); ++index) {
        instance.requirements[index] = {.service = text(services[index].first), .flags = 0, .resolved = services[index].second};
    }
    instance.requirements.back().flags = HAYLEN_REQUIREMENT_OPTIONAL;

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = text(kId);
    definition->name = text("Web View");
    definition->version = text("1.0.0");
    definition->requirements = instance.requirements.data();
    definition->requirementCount = instance.requirements.size();
    definition->self = &instance;
    definition->start = &WebViewEngine::start;
    definition->stop = &WebViewEngine::stop;
    return HAYLEN_RESULT_OK;
}

HaylenString WebViewEngine::text(std::string_view value) {
    return {value.data(), value.size()};
}

HaylenResult WebViewEngine::fail(HaylenError* error, std::string_view message) {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, text(message), text({}));
    }

    return HAYLEN_RESULT_FAILED;
}

// The plugin starts with the first engine that needs it and keeps its own copy of the services of the process, which outlive every engine.
HaylenResult WebViewEngine::start(void* self, const HaylenKernel* kernel, HaylenError* error) {
    static_cast<void>(kernel);
    auto* part = static_cast<WebViewEngine*>(self);
    if (part->hasPlatformPart()) {
        return HAYLEN_RESULT_OK;
    }

    if (part->plugin == nullptr) {
        part->plugin = new WebViewPlugin(WebViewBridge(part->services), part->nativeHandles);
    }

    return part->addHandlers(error);
}

// Ends the owner of the handlers, which removes them.
void WebViewEngine::stop(void* self) {
    auto* part = static_cast<WebViewEngine*>(self);
    if (part->owner == 0) {
        return;
    }

    static_cast<const HaylenCoreLifetimesTable*>(part->lifetimes.table)->end(part->lifetimes.self, std::exchange(part->owner, 0));
}

// No exception of the plugin crosses the contract, so a failure answers the call with its sentence.
HaylenResult WebViewEngine::call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    const auto* part = static_cast<const WebViewEngine*>(self);
    try {
        part->plugin->handle(*call);
        return HAYLEN_RESULT_OK;
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }
}

void WebViewEngine::cancel(void* self, std::uint64_t id) {
    const auto* part = static_cast<const WebViewEngine*>(self);
    part->plugin->cancel(id);
}

bool WebViewEngine::hasPlatformPart() const {
    if (calls.table == nullptr) {
        return false;
    }

    HaylenPlatformNativeCallsPlugins plugins{};
    plugins.header.type = HAYLEN_PLATFORM_NATIVE_CALLS_PLUGINS_TYPE;
    if (static_cast<const HaylenPlatformNativeCallsTable*>(calls.table)->getPlugins(calls.self, &plugins, nullptr) != HAYLEN_RESULT_OK) {
        return false;
    }

    const std::span ids(plugins.ids, plugins.idsCount);
    return std::ranges::any_of(ids, [](HaylenString id) { return std::string_view(id.data, id.size) == kId; });
}

// Adds the maker of the view and the handler of every method under an owner that ends when the engine stops the part.
HaylenResult WebViewEngine::addHandlers(HaylenError* error) {
    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    const HaylenResult created = static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->create(lifetimes.self, &options, &owner, error);
    if (created != HAYLEN_RESULT_OK) {
        return created;
    }

    HaylenHandle handle = 0;
    const HaylenObject maker{&WebViewPlugin::kMakerTable, plugin};
    const auto* makerTable = static_cast<const HaylenPlatformNativeViewMakersTable*>(makers.table);
    const HaylenResult made = makerTable->add(makers.self, text(kId), text("page"), maker, owner, &handle, error);
    if (made != HAYLEN_RESULT_OK) {
        return made;
    }

    const HaylenObject handler{&kHandlerTable, this};
    const auto* table = static_cast<const HaylenPlatformBridgeHandlersTable*>(handlers.table);
    for (const std::string_view method : WebViewPlugin::kMethods) {
        const HaylenResult added = table->add(handlers.self, text(method), handler, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    return HAYLEN_RESULT_OK;
}

} // namespace webview
