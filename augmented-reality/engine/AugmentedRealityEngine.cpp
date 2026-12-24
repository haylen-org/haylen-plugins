#include "AugmentedRealityEngine.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

#include <haylen/contract/c/HaylenContractVersion.h>
#include <haylen/contract/c/HaylenCore.h>
#include <haylen/contract/c/HaylenPlatform.h>
#include <haylen/contract/c/HaylenXr.h>

#include "ArPlatform.hpp"
#include "Contract.hpp"

// The entry of the plugin, which the generated project of the app lists by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_augmented_reality(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return augmented_reality_plugin::AugmentedRealityEngine::define(definition);
}

namespace augmented_reality_plugin {

// An app that removes the XR plugin of the engine has no runtimes, and the plugin then adds none. An app that runs inside another one has no window, and the runtime then answers that it opens no session.
HaylenResult AugmentedRealityEngine::define(HaylenPluginDefinition* definition) {
    auto part = std::make_unique<AugmentedRealityEngine>();
    const std::array<std::pair<const char*, HaylenObject*>, 7> services{{
        {HAYLEN_CORE_LIFETIMES_SERVICE, &part->lifetimes},
        {HAYLEN_CORE_TYPES_SERVICE, &part->types},
        {HAYLEN_CORE_EVENTS_SERVICE, &part->events},
        {HAYLEN_CORE_LOG_SERVICE, &part->log},
        {HAYLEN_PLATFORM_WINDOW_SERVICE, &part->window},
        {HAYLEN_PLATFORM_NATIVE_HANDLES_SERVICE, &part->handles},
        {HAYLEN_XR_RUNTIMES_SERVICE, &part->runtimes},
    }};
    for (std::size_t index = 0; index < services.size(); ++index) {
        part->requirements[index] = {.service = Contract::text(services[index].first), .flags = 0, .resolved = services[index].second};
    }

    part->requirements[4].flags = HAYLEN_REQUIREMENT_OPTIONAL;
    part->requirements.back().flags = HAYLEN_REQUIREMENT_OPTIONAL;

    part->hook = {};
    part->hook.stage = Contract::text("haylen.stage.platform");
    part->hook.before = {.items = kBeforeXr.data(), .count = kBeforeXr.size()};
    part->hook.run = &AugmentedRealityEngine::update;

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = Contract::text("augmented-reality");
    definition->name = Contract::text("Augmented Reality");
    definition->version = Contract::text("1.0.0");
    definition->requirements = part->requirements.data();
    definition->requirementCount = part->requirements.size();
    definition->stages = &part->hook;
    definition->stageCount = 1;
    definition->start = &AugmentedRealityEngine::start;
    definition->stop = &AugmentedRealityEngine::stop;
    definition->release = &AugmentedRealityEngine::release;
    definition->self = part.release();
    return HAYLEN_RESULT_OK;
}

HaylenResult AugmentedRealityEngine::start(void* self, const HaylenKernel*, HaylenError* error) {
    auto* plugin = static_cast<AugmentedRealityEngine*>(self);
    if (plugin->runtimes.table == nullptr) {
        return HAYLEN_RESULT_OK;
    }

    // clang-format off
    return Contract::guard(error, [&] {
        return plugin->addRuntime(error);
    });
    // clang-format on
}

// The end of the owner removes the runtime and the listeners of the app.
void AugmentedRealityEngine::stop(void* self) {
    auto* plugin = static_cast<AugmentedRealityEngine*>(self);
    if (plugin->owner != 0) {
        static_cast<const HaylenCoreLifetimesTable*>(plugin->lifetimes.table)->end(plugin->lifetimes.self, std::exchange(plugin->owner, 0));
    }

    plugin->runtime.stop();
}

// The engine stops only a part that started, so the owner that a failed start left ends here. The sessions that the engine released after the part stopped are gone by now.
void AugmentedRealityEngine::release(void* self) {
    stop(self);
    const std::unique_ptr<AugmentedRealityEngine> plugin(static_cast<AugmentedRealityEngine*>(self));
}

HaylenResult AugmentedRealityEngine::update(void* self, const HaylenStageContext*, HaylenError* error) {
    // clang-format off
    return Contract::guard(error, [&] {
        static_cast<AugmentedRealityEngine*>(self)->runtime.update();
        return HAYLEN_RESULT_OK;
    });
    // clang-format on
}

HaylenResult AugmentedRealityEngine::follow(void* user, const HaylenStruct*, HaylenError* error) {
    // clang-format off
    return Contract::guard(error, [&] {
        const auto* listener = static_cast<const Listener*>(user);
        listener->plugin->runtime.setActive(listener->active);
        return HAYLEN_RESULT_OK;
    });
    // clang-format on
}

HaylenResult AugmentedRealityEngine::addRuntime(HaylenError* error) {
    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    const HaylenResult created = static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->create(lifetimes.self, &options, &owner, error);
    if (created != HAYLEN_RESULT_OK) {
        return created;
    }

    runtime.start(ArPlatform::create(handles), {.window = window, .log = log});
    background = {.plugin = this, .active = false};
    foreground = {.plugin = this, .active = true};
    const HaylenResult hidden = listen(Contract::text("AppBackground"), background, error);
    if (hidden != HAYLEN_RESULT_OK) {
        return hidden;
    }

    const HaylenResult shown = listen(Contract::text("AppActive"), foreground, error);
    if (shown != HAYLEN_RESULT_OK) {
        return shown;
    }

    HaylenHandle handle = 0;
    return static_cast<const HaylenXrRuntimesTable*>(runtimes.table)->add(runtimes.self, runtime.getObject(), owner, &handle, error);
}

HaylenResult AugmentedRealityEngine::listen(HaylenString event, Listener& listener, HaylenError* error) {
    std::uint32_t type = 0;
    const HaylenResult found = static_cast<const HaylenCoreTypesTable*>(types.table)->find(types.self, event, &type, error);
    if (found != HAYLEN_RESULT_OK) {
        return found;
    }

    HaylenCoreEventsListenOptions options{};
    options.header.type = HAYLEN_CORE_EVENTS_LISTEN_OPTIONS_TYPE;
    options.owner = owner;
    return static_cast<const HaylenCoreEventsTable*>(events.table)->listen(events.self, type, {&AugmentedRealityEngine::follow, &listener, nullptr}, &options, error);
}

} // namespace augmented_reality_plugin
