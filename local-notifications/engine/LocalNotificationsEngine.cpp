#include "LocalNotificationsEngine.hpp"

#include <algorithm>
#include <exception>
#include <memory>
#include <span>
#include <utility>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"

#if defined(_WIN32)
#include "WindowsNotificationsProcess.hpp"
#endif

// The entry of the plugin, which the generated project of the app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_local_notifications(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return local_notifications_plugin::LocalNotificationsEngine::define(definition);
}

namespace local_notifications_plugin {

const HaylenPlatformBridgeHandlerTable LocalNotificationsEngine::kHandlerTable{&LocalNotificationsEngine::call, &LocalNotificationsEngine::cancel};

// The native calls of the platform are optional, since only a platform with native parts in a language of its own has them, and so is the window, which tells the app of the process from an embedded app, which has none.
HaylenResult LocalNotificationsEngine::define(HaylenPluginDefinition* definition) {
    auto part = std::make_unique<LocalNotificationsEngine>();
    part->require(HAYLEN_CORE_LIFETIMES_SERVICE, part->lifetimes);
    part->require(HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE, part->handlers);
    part->require(HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE, part->nativeReplies);
    part->require(HAYLEN_PLATFORM_NATIVE_CALLS_SERVICE, part->calls, HAYLEN_REQUIREMENT_OPTIONAL);
#if defined(_WIN32)
    part->require(HAYLEN_CORE_LOG_SERVICE, part->log);
    part->require(WindowsNotificationsProcess::kTaps, part->taps);
    part->require(HAYLEN_PLATFORM_WINDOW_SERVICE, part->window, HAYLEN_REQUIREMENT_OPTIONAL);
#endif

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = text(kId);
    definition->name = text("Local Notifications");
    definition->version = text("1.0.0");
    definition->requirements = part->requirements.data();
    definition->requirementCount = part->requirements.size();
    definition->start = &LocalNotificationsEngine::start;
    definition->stop = &LocalNotificationsEngine::stop;
    definition->release = &LocalNotificationsEngine::release;
    definition->self = part.release();
    return HAYLEN_RESULT_OK;
}

HaylenString LocalNotificationsEngine::text(std::string_view value) {
    return {value.data(), value.size()};
}

HaylenResult LocalNotificationsEngine::fail(HaylenError* error, std::string_view message) {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, text(message), text({}));
    }

    return HAYLEN_RESULT_FAILED;
}

HaylenResult LocalNotificationsEngine::start(void* self, const HaylenKernel*, HaylenError* error) {
    auto* part = static_cast<LocalNotificationsEngine*>(self);
    if (part->hasPlatformPart()) {
        return HAYLEN_RESULT_OK;
    }

    try {
        part->replies = std::make_shared<LocalNotificationsReplies>(part->nativeReplies);
        part->plugin = part->makePlugin();
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }

    return part->addHandlers(error);
}

// The end of the owner removes the handlers first, so no call arrives anymore, and then the engine hears no more answers while the plugin ends its work.
void LocalNotificationsEngine::stop(void* self) {
    auto* part = static_cast<LocalNotificationsEngine*>(self);
    if (part->owner != 0) {
        static_cast<const HaylenCoreLifetimesTable*>(part->lifetimes.table)->end(part->lifetimes.self, std::exchange(part->owner, 0));
    }

    if (part->replies) {
        part->replies->close();
    }

    part->plugin.reset();
    part->replies.reset();
}

// The engine stops only a part that started, so what a failed start left ends here.
void LocalNotificationsEngine::release(void* self) {
    stop(self);
    const std::unique_ptr<LocalNotificationsEngine> part(static_cast<LocalNotificationsEngine*>(self));
}

// No exception of the plugin crosses the contract, so a failure answers the call with its sentence.
HaylenResult LocalNotificationsEngine::call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    const auto* part = static_cast<const LocalNotificationsEngine*>(self);
    try {
        part->plugin->handle(*call);
        return HAYLEN_RESULT_OK;
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }
}

void LocalNotificationsEngine::cancel(void* self, std::uint64_t id) {
    const auto* part = static_cast<const LocalNotificationsEngine*>(self);
    part->plugin->cancel(id);
}

bool LocalNotificationsEngine::hasPlatformPart() const {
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

void LocalNotificationsEngine::require(const char* service, HaylenObject& resolved, std::uint32_t flags) {
    requirements.push_back({.service = text(service), .flags = flags, .resolved = &resolved});
}

std::unique_ptr<LocalNotificationsEngine::Plugin> LocalNotificationsEngine::makePlugin() const {
#if defined(_WIN32)
    const Plugin::Services services{.log = log, .taps = window.table != nullptr ? taps : HaylenObject{}};
    return std::make_unique<Plugin>(LocalNotificationsBridge(replies), services);
#else
    return std::make_unique<Plugin>(LocalNotificationsBridge(replies));
#endif
}

// Adds the handler of every method under an owner that ends when the engine stops the part.
HaylenResult LocalNotificationsEngine::addHandlers(HaylenError* error) {
    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    const HaylenResult created = static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->create(lifetimes.self, &options, &owner, error);
    if (created != HAYLEN_RESULT_OK) {
        return created;
    }

    HaylenHandle handle = 0;
    const HaylenObject handler{&kHandlerTable, this};
    const auto* table = static_cast<const HaylenPlatformBridgeHandlersTable*>(handlers.table);
    for (const std::string_view method : Plugin::kMethods) {
        const HaylenResult added = table->add(handlers.self, text(method), handler, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    return HAYLEN_RESULT_OK;
}

} // namespace local_notifications_plugin
