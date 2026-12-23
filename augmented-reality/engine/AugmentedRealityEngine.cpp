#include "AugmentedRealityEngine.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>

#include <haylen/contract/c/HaylenContractVersion.h>
#include <haylen/contract/c/HaylenCore.h>
#include <haylen/contract/c/HaylenPlatform.h>
#include <haylen/contract/c/HaylenXr.h>

#include "ArPlatform.hpp"
#include "Contract.hpp"

// The entry of the plugin, which the generated project of the app lists by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_augmented_reality(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return augmented_reality::AugmentedRealityEngine::define(definition);
}

namespace augmented_reality {

// An app that removes the XR plugin of the engine has no runtimes, and the plugin then adds none.
HaylenResult AugmentedRealityEngine::define(HaylenPluginDefinition* definition) {
    AugmentedRealityEngine& instance = getInstance();
    const std::array<std::pair<const char*, HaylenObject*>, 7> services{{
        {HAYLEN_CORE_LIFETIMES_SERVICE, &instance.lifetimes},
        {HAYLEN_CORE_TYPES_SERVICE, &instance.types},
        {HAYLEN_CORE_EVENTS_SERVICE, &instance.events},
        {HAYLEN_CORE_LOG_SERVICE, &instance.log},
        {HAYLEN_PLATFORM_WINDOW_SERVICE, &instance.window},
        {HAYLEN_PLATFORM_NATIVE_HANDLES_SERVICE, &instance.handles},
        {HAYLEN_XR_RUNTIMES_SERVICE, &instance.runtimes},
    }};
    for (std::size_t index = 0; index < services.size(); ++index) {
        instance.requirements[index] = {.service = Contract::text(services[index].first), .flags = 0, .resolved = services[index].second};
    }

    instance.requirements.back().flags = HAYLEN_REQUIREMENT_OPTIONAL;

    instance.hook = {};
    instance.hook.stage = Contract::text("haylen.stage.platform");
    instance.hook.before = {.items = kBeforeXr.data(), .count = kBeforeXr.size()};
    instance.hook.run = &AugmentedRealityEngine::update;

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = Contract::text("augmented-reality");
    definition->name = Contract::text("Augmented Reality");
    definition->version = Contract::text("1.0.0");
    definition->requirements = instance.requirements.data();
    definition->requirementCount = instance.requirements.size();
    definition->stages = &instance.hook;
    definition->stageCount = 1;
    definition->self = &instance;
    definition->start = &AugmentedRealityEngine::start;
    definition->stop = &AugmentedRealityEngine::stop;
    return HAYLEN_RESULT_OK;
}

AugmentedRealityEngine& AugmentedRealityEngine::getInstance() {
    static auto* instance = new AugmentedRealityEngine();
    return *instance;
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

} // namespace augmented_reality
