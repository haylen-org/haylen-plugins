#include "PushNotificationsEngine.hpp"

#include <exception>
#include <memory>
#include <utility>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"

// The entry of the plugin, which the generated project of the app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_push_notifications(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return push_notifications_plugin::PushNotificationsEngine::define(definition);
}

namespace push_notifications_plugin {

const HaylenPlatformBridgeHandlerTable PushNotificationsEngine::kHandlerTable{&PushNotificationsEngine::call, &PushNotificationsEngine::cancel};

HaylenResult PushNotificationsEngine::define(HaylenPluginDefinition* definition) {
    auto part = std::make_unique<PushNotificationsEngine>();
    part->require(HAYLEN_CORE_LIFETIMES_SERVICE, part->lifetimes);
    part->require(HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE, part->handlers);
    part->require(HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE, part->nativeReplies);

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = text(kId);
    definition->name = text("Push Notifications");
    definition->version = text("1.0.0");
    definition->requirements = part->requirements.data();
    definition->requirementCount = part->requirements.size();
    definition->start = &PushNotificationsEngine::start;
    definition->stop = &PushNotificationsEngine::stop;
    definition->release = &PushNotificationsEngine::release;
    definition->self = part.release();
    return HAYLEN_RESULT_OK;
}

HaylenString PushNotificationsEngine::text(std::string_view value) {
    return {value.data(), value.size()};
}

HaylenResult PushNotificationsEngine::fail(HaylenError* error, std::string_view message) {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, text(message), text({}));
    }

    return HAYLEN_RESULT_FAILED;
}

HaylenResult PushNotificationsEngine::start(void* self, const HaylenKernel*, HaylenError* error) {
    auto* part = static_cast<PushNotificationsEngine*>(self);
    try {
        part->replies = std::make_shared<PushNotificationsReplies>(part->nativeReplies);
        part->plugin = std::make_unique<WindowsPushNotifications>(PushNotificationsBridge(part->replies));
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }

    return part->addHandlers(error);
}

// The end of the owner removes the handlers first, so no call arrives anymore, and then the engine hears no more answers while the plugin ends its work.
void PushNotificationsEngine::stop(void* self) {
    auto* part = static_cast<PushNotificationsEngine*>(self);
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
void PushNotificationsEngine::release(void* self) {
    stop(self);
    const std::unique_ptr<PushNotificationsEngine> part(static_cast<PushNotificationsEngine*>(self));
}

// No exception of the plugin crosses the contract, so a failure answers the call with its sentence.
HaylenResult PushNotificationsEngine::call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    const auto* part = static_cast<const PushNotificationsEngine*>(self);
    try {
        part->plugin->handle(*call);
        return HAYLEN_RESULT_OK;
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }
}

// The engine drops the answer of a call that the app gave up, and the work of each one is short.
void PushNotificationsEngine::cancel(void*, std::uint64_t) {}

void PushNotificationsEngine::require(const char* service, HaylenObject& resolved) {
    requirements.push_back({.service = text(service), .flags = 0, .resolved = &resolved});
}

// Adds the handler of every method under an owner that ends when the engine stops the part.
HaylenResult PushNotificationsEngine::addHandlers(HaylenError* error) {
    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    const HaylenResult created = static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->create(lifetimes.self, &options, &owner, error);
    if (created != HAYLEN_RESULT_OK) {
        return created;
    }

    HaylenHandle handle = 0;
    const HaylenObject handler{&kHandlerTable, this};
    const auto* table = static_cast<const HaylenPlatformBridgeHandlersTable*>(handlers.table);
    for (const std::string_view method : WindowsPushNotifications::kMethods) {
        const HaylenResult added = table->add(handlers.self, text(method), handler, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    return HAYLEN_RESULT_OK;
}

} // namespace push_notifications_plugin
