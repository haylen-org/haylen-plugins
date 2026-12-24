#include "HapticFeedbackEngine.hpp"

#include <algorithm>
#include <exception>
#include <memory>
#include <span>
#include <utility>

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"

// The entry of the plugin, which the generated project of the app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_haptic_feedback(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return haptic_feedback_plugin::HapticFeedbackEngine::define(definition);
}

namespace haptic_feedback_plugin {

const HaylenPlatformBridgeHandlerTable HapticFeedbackEngine::kHandlerTable{&HapticFeedbackEngine::call, &HapticFeedbackEngine::cancel};

// The native calls of the platform are optional, since only a platform with native parts in a language of its own has them.
HaylenResult HapticFeedbackEngine::define(HaylenPluginDefinition* definition) {
    auto part = std::make_unique<HapticFeedbackEngine>();
    const std::array<std::pair<const char*, HaylenObject*>, 4> services{{
        {HAYLEN_CORE_LIFETIMES_SERVICE, &part->lifetimes},
        {HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE, &part->handlers},
        {HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE, &part->nativeReplies},
        {HAYLEN_PLATFORM_NATIVE_CALLS_SERVICE, &part->calls},
    }};
    for (std::size_t index = 0; index < services.size(); ++index) {
        part->requirements[index] = {.service = text(services[index].first), .flags = 0, .resolved = services[index].second};
    }
    part->requirements.back().flags = HAYLEN_REQUIREMENT_OPTIONAL;

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = text(kId);
    definition->name = text("Haptic Feedback");
    definition->version = text("1.0.0");
    definition->requirements = part->requirements.data();
    definition->requirementCount = part->requirements.size();
    definition->start = &HapticFeedbackEngine::start;
    definition->stop = &HapticFeedbackEngine::stop;
    definition->release = &HapticFeedbackEngine::release;
    definition->self = part.release();
    return HAYLEN_RESULT_OK;
}

HaylenString HapticFeedbackEngine::text(std::string_view value) {
    return {value.data(), value.size()};
}

HaylenResult HapticFeedbackEngine::fail(HaylenError* error, std::string_view message) {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, text(message), text({}));
    }

    return HAYLEN_RESULT_FAILED;
}

HaylenResult HapticFeedbackEngine::start(void* self, const HaylenKernel*, HaylenError* error) {
    auto* part = static_cast<HapticFeedbackEngine*>(self);
    if (part->hasPlatformPart()) {
        return HAYLEN_RESULT_OK;
    }

    try {
        part->replies = std::make_shared<HapticFeedbackReplies>(part->nativeReplies);
        part->plugin = std::make_unique<HapticFeedbackPlugin>(HapticFeedbackBridge(part->replies));
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }

    return part->addHandlers(error);
}

// The end of the owner removes the handlers first, so no call arrives anymore, and then the engine hears no more answers while the plugin ends its work.
void HapticFeedbackEngine::stop(void* self) {
    auto* part = static_cast<HapticFeedbackEngine*>(self);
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
void HapticFeedbackEngine::release(void* self) {
    stop(self);
    const std::unique_ptr<HapticFeedbackEngine> part(static_cast<HapticFeedbackEngine*>(self));
}

// No exception of the plugin crosses the contract, so a failure answers the call with its sentence.
HaylenResult HapticFeedbackEngine::call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    const auto* part = static_cast<const HapticFeedbackEngine*>(self);
    try {
        part->plugin->handle(*call);
        return HAYLEN_RESULT_OK;
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }
}

void HapticFeedbackEngine::cancel(void* self, std::uint64_t id) {
    const auto* part = static_cast<const HapticFeedbackEngine*>(self);
    part->plugin->cancel(id);
}

bool HapticFeedbackEngine::hasPlatformPart() const {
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

// Adds the handler of every method under an owner that ends when the engine stops the part.
HaylenResult HapticFeedbackEngine::addHandlers(HaylenError* error) {
    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    const HaylenResult created = static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->create(lifetimes.self, &options, &owner, error);
    if (created != HAYLEN_RESULT_OK) {
        return created;
    }

    HaylenHandle handle = 0;
    const HaylenObject handler{&kHandlerTable, this};
    const auto* table = static_cast<const HaylenPlatformBridgeHandlersTable*>(handlers.table);
    for (const std::string_view method : HapticFeedbackPlugin::kMethods) {
        const HaylenResult added = table->add(handlers.self, text(method), handler, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    return HAYLEN_RESULT_OK;
}

} // namespace haptic_feedback_plugin
