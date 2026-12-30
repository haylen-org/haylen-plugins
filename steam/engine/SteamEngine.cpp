#include "SteamEngine.hpp"

#include <string>
#include <utility>

#include "Contract.hpp"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/contract/c/HaylenPlatform.h"

extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_steam_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static_cast<void>(kernel);
    return steam_plugin::SteamEngine::define(definition);
}

namespace steam_plugin {

HaylenResult SteamEngine::define(HaylenPluginDefinition* definition) {
    auto part = std::make_unique<SteamEngine>();
    constexpr std::uint32_t kNetwork = HAYLEN_REQUIREMENT_ENGINE | HAYLEN_REQUIREMENT_OPTIONAL;
    part->requirements = {{
        {.service = Contract::text(HAYLEN_CORE_LIFETIMES_SERVICE), .flags = 0, .resolved = &part->lifetimes},
        {.service = Contract::text(HAYLEN_CORE_PROCESS_SERVICE), .flags = 0, .resolved = &part->process},
        {.service = Contract::text(HAYLEN_CORE_LOG_SERVICE), .flags = 0, .resolved = &part->logs},
        {.service = Contract::text(HAYLEN_CORE_PLUGIN_PARAMETERS_SERVICE), .flags = 0, .resolved = &part->parameters},
        {.service = Contract::text(HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE), .flags = 0, .resolved = &part->services.replies},
        {.service = Contract::text(HAYLEN_NET_TRANSPORTS_SERVICE), .flags = kNetwork, .resolved = &part->registries.transports},
        {.service = Contract::text(HAYLEN_NET_MATCHMAKERS_SERVICE), .flags = kNetwork, .resolved = &part->registries.matchmakers},
        {.service = Contract::text(HAYLEN_NET_AUTHENTICATORS_SERVICE), .flags = kNetwork, .resolved = &part->registries.authenticators},
    }};
    part->provisions = {{
        {.service = Contract::text(HAYLEN_PLATFORM_TEXT_INPUT_SERVICE), .object = {&SteamKeyboard::kTable, &part->keyboard}, .flags = HAYLEN_PROVISION_WRAPS, .wrapped = &part->keyboard.wrapped, .before = {}, .after = {}},
    }};

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = Contract::text(kId);
    definition->name = Contract::text("Steam");
    definition->version = Contract::text("1.0.0");
    definition->provisions = part->provisions.data();
    definition->provisionCount = part->provisions.size();
    definition->requirements = part->requirements.data();
    definition->requirementCount = part->requirements.size();
    definition->startProcess = &SteamEngine::startProcess;
    definition->stopProcess = &SteamEngine::stopProcess;
    definition->start = &SteamEngine::start;
    definition->stop = &SteamEngine::stop;
    definition->release = &SteamEngine::release;
    definition->self = part.release();
    return HAYLEN_RESULT_OK;
}

// An app that runs without Steam, such as a build for another store, keeps running, and the Lua API answers why Steam is not there.
HaylenResult SteamEngine::startProcess(void* self, const HaylenKernel*, HaylenError* error) {
    auto* part = static_cast<SteamEngine*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        HaylenVariant values{};
        const auto* table = static_cast<const HaylenCorePluginParametersTable*>(part->parameters.table);
        const HaylenResult read = table->get(part->parameters.self, Contract::text(kId), &values, error);
        if (read != HAYLEN_RESULT_OK) {
            return read;
        }

        std::string reason;
        const SteamClient::Start started = part->client.start(values, reason, [part](std::string_view message) { part->log(HAYLEN_CORE_LOG_LEVEL_ERROR, message); });
        if (started == SteamClient::Start::Relaunch) {
            return static_cast<const HaylenCoreProcessTable*>(part->process.table)->exit(part->process.self, 0, Contract::text(reason), error);
        }
        if (started == SteamClient::Start::Unavailable) {
            part->log(HAYLEN_CORE_LOG_LEVEL_WARNING, reason);
        }
        return HAYLEN_RESULT_OK;
    });
}

void SteamEngine::stopProcess(void* self) {
    static_cast<SteamEngine*>(self)->client.shutdown();
}

HaylenResult SteamEngine::start(void* self, const HaylenKernel* kernel, HaylenError* error) {
    auto* part = static_cast<SteamEngine*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        part->session = std::make_unique<SteamSession>(part->client, part->keyboard, SteamBridge(part->services));
        return part->session->start(kernel, part->lifetimes, part->registries, error);
    });
}

void SteamEngine::stop(void* self) {
    static_cast<SteamEngine*>(self)->session.reset();
}

void SteamEngine::release(void* self) {
    const std::unique_ptr<SteamEngine> part(static_cast<SteamEngine*>(self));
}

void SteamEngine::log(std::uint32_t level, std::string_view message) const {
    HaylenCoreLogRecord record{};
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.level = level;
    record.message = Contract::text(message);
    static_cast<const HaylenCoreLogTable*>(logs.table)->write(logs.self, &record, nullptr);
}

} // namespace steam_plugin
