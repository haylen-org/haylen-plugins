#include "AudioPlayerEngine.hpp"

#include <algorithm>
#include <exception>
#include <memory>
#include <span>
#include <utility>

#include "AudioPlayerProcess.hpp"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"

// The entry of the plugin, which the generated project of the app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_audio_player(const HaylenKernel*, HaylenPluginDefinition* definition) {
    return audio_player_plugin::AudioPlayerEngine::define(definition);
}

namespace audio_player_plugin {

const HaylenPlatformBridgeHandlerTable AudioPlayerEngine::kHandlerTable{&AudioPlayerEngine::call, &AudioPlayerEngine::cancel};

// The window is optional, since it tells the app of the process from an embedded app, which has none, and so are the native calls of the platform, which only a platform with native parts in a language of its own has.
HaylenResult AudioPlayerEngine::define(HaylenPluginDefinition* definition) {
    auto part = std::make_unique<AudioPlayerEngine>();
    const std::array<std::pair<const char*, HaylenObject*>, 6> services{{
        {HAYLEN_CORE_LIFETIMES_SERVICE, &part->lifetimes},
        {HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE, &part->handlers},
        {HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE, &part->nativeReplies},
        {AudioPlayerProcess::kKeptPlayer, &part->keptPlayer},
        {HAYLEN_PLATFORM_WINDOW_SERVICE, &part->window},
        {HAYLEN_PLATFORM_NATIVE_CALLS_SERVICE, &part->calls},
    }};
    for (std::size_t index = 0; index < services.size(); ++index) {
        part->requirements[index] = {.service = text(services[index].first), .flags = 0, .resolved = services[index].second};
    }
    for (HaylenServiceRequirement& requirement : std::span(part->requirements).last(2)) {
        requirement.flags = HAYLEN_REQUIREMENT_OPTIONAL;
    }

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_ENGINE;
    definition->id = text(kId);
    definition->name = text("Audio Player");
    definition->version = text("1.0.0");
    definition->requirements = part->requirements.data();
    definition->requirementCount = part->requirements.size();
    definition->start = &AudioPlayerEngine::start;
    definition->stop = &AudioPlayerEngine::stop;
    definition->release = &AudioPlayerEngine::release;
    definition->self = part.release();
    return HAYLEN_RESULT_OK;
}

HaylenString AudioPlayerEngine::text(std::string_view value) {
    return {value.data(), value.size()};
}

HaylenResult AudioPlayerEngine::fail(HaylenError* error, std::string_view message) {
    if (error != nullptr && error->write != nullptr) {
        error->write(error->user, text(message), text({}));
    }

    return HAYLEN_RESULT_FAILED;
}

HaylenResult AudioPlayerEngine::start(void* self, const HaylenKernel*, HaylenError* error) {
    auto* part = static_cast<AudioPlayerEngine*>(self);
    if (part->hasPlatformPart()) {
        return HAYLEN_RESULT_OK;
    }

    try {
        part->replies = std::make_shared<AudioPlayerReplies>(part->nativeReplies);
        part->plugin = std::make_unique<AudioPlayerPlugin>(AudioPlayerBridge(part->replies), part->window.table != nullptr ? part->keptPlayer : HaylenObject{});
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }

    return part->addHandlers(error);
}

// The end of the owner removes the handlers first, so no call arrives anymore, and then the engine hears no more answers while the plugin ends its work.
void AudioPlayerEngine::stop(void* self) {
    auto* part = static_cast<AudioPlayerEngine*>(self);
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
void AudioPlayerEngine::release(void* self) {
    stop(self);
    const std::unique_ptr<AudioPlayerEngine> part(static_cast<AudioPlayerEngine*>(self));
}

// No exception of the plugin crosses the contract, so a failure answers the call with its sentence.
HaylenResult AudioPlayerEngine::call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    const auto* part = static_cast<const AudioPlayerEngine*>(self);
    try {
        part->plugin->handle(*call);
        return HAYLEN_RESULT_OK;
    } catch (const std::exception& failure) {
        return fail(error, failure.what());
    }
}

void AudioPlayerEngine::cancel(void* self, std::uint64_t id) {
    const auto* part = static_cast<const AudioPlayerEngine*>(self);
    part->plugin->cancel(id);
}

bool AudioPlayerEngine::hasPlatformPart() const {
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
HaylenResult AudioPlayerEngine::addHandlers(HaylenError* error) {
    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    const HaylenResult created = static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->create(lifetimes.self, &options, &owner, error);
    if (created != HAYLEN_RESULT_OK) {
        return created;
    }

    HaylenHandle handle = 0;
    const HaylenObject handler{&kHandlerTable, this};
    const auto* table = static_cast<const HaylenPlatformBridgeHandlersTable*>(handlers.table);
    for (const std::string_view method : AudioPlayerPlugin::kMethods) {
        const HaylenResult added = table->add(handlers.self, text(method), handler, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    return HAYLEN_RESULT_OK;
}

} // namespace audio_player_plugin
