#include "EpicOnlineServicesEngine.hpp"

#include <string>

#include "Contract.hpp"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/contract/c/HaylenPlatform.h"

extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_epic_online_services_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
    static_cast<void>(kernel);
    return epic_online_services_plugin::EpicOnlineServicesEngine::define(definition);
}

namespace epic_online_services_plugin {

HaylenResult EpicOnlineServicesEngine::define(HaylenPluginDefinition* definition) {
    auto part = std::make_unique<EpicOnlineServicesEngine>();
    constexpr std::uint32_t kNetwork = HAYLEN_REQUIREMENT_ENGINE | HAYLEN_REQUIREMENT_OPTIONAL;
    part->requirements = {{
        {.service = Contract::text(HAYLEN_CORE_LIFETIMES_SERVICE), .flags = 0, .resolved = &part->lifetimes},
        {.service = Contract::text(HAYLEN_CORE_LOG_SERVICE), .flags = 0, .resolved = &part->logs},
        {.service = Contract::text(HAYLEN_CORE_PLUGIN_PARAMETERS_SERVICE), .flags = 0, .resolved = &part->parameters},
        {.service = Contract::text(HAYLEN_PLATFORM_NATIVE_REPLIES_SERVICE), .flags = 0, .resolved = &part->services.replies},
        {.service = Contract::text(HAYLEN_NET_TRANSPORTS_SERVICE), .flags = kNetwork, .resolved = &part->registries.transports},
        {.service = Contract::text(HAYLEN_NET_MATCHMAKERS_SERVICE), .flags = kNetwork, .resolved = &part->registries.matchmakers},
        {.service = Contract::text(HAYLEN_NET_AUTHENTICATORS_SERVICE), .flags = kNetwork, .resolved = &part->registries.authenticators},
    }};

    *definition = {};
    definition->contractVersion = HAYLEN_CONTRACT_VERSION;
    definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
    definition->id = Contract::text(kId);
    definition->name = Contract::text("Epic Online Services");
    definition->version = Contract::text("1.0.0");
    definition->requirements = part->requirements.data();
    definition->requirementCount = part->requirements.size();
    definition->startProcess = &EpicOnlineServicesEngine::startProcess;
    definition->stopProcess = &EpicOnlineServicesEngine::stopProcess;
    definition->start = &EpicOnlineServicesEngine::start;
    definition->stop = &EpicOnlineServicesEngine::stop;
    definition->release = &EpicOnlineServicesEngine::release;
    definition->self = part.release();
    return HAYLEN_RESULT_OK;
}

HaylenResult EpicOnlineServicesEngine::startProcess(void* self, const HaylenKernel*, HaylenError* error) {
    auto* part = static_cast<EpicOnlineServicesEngine*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        HaylenVariant values{};
        const auto* table = static_cast<const HaylenCorePluginParametersTable*>(part->parameters.table);
        const HaylenResult read = table->get(part->parameters.self, Contract::text(kId), &values, error);
        if (read != HAYLEN_RESULT_OK) {
            return read;
        }

        std::string failure;
        part->settings = EosSettings::read(values, failure);
        if (!part->settings) {
            part->client.refuse(failure);
            part->log(HAYLEN_CORE_LOG_LEVEL_WARNING, failure);
            return HAYLEN_RESULT_OK;
        }

        part->startClient();
        return HAYLEN_RESULT_OK;
    });
}

void EpicOnlineServicesEngine::stopProcess(void* self) {
    static_cast<EpicOnlineServicesEngine*>(self)->client.shutdown();
    logging = nullptr;
}

HaylenResult EpicOnlineServicesEngine::start(void* self, const HaylenKernel* kernel, HaylenError* error) {
    auto* part = static_cast<EpicOnlineServicesEngine*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        if (!part->client.hasStarted()) {
            part->startClient();
        }
        part->session = std::make_unique<EosSession>(part->client, EpicOnlineServicesBridge(part->services));
        return part->session->start(kernel, part->lifetimes, part->registries, error);
    });
}

void EpicOnlineServicesEngine::stop(void* self) {
    static_cast<EpicOnlineServicesEngine*>(self)->session.reset();
}

void EpicOnlineServicesEngine::release(void* self) {
    const std::unique_ptr<EpicOnlineServicesEngine> part(static_cast<EpicOnlineServicesEngine*>(self));
}

// An app that runs without the SDK, such as a build for a store that needs none of it, keeps running, and the Lua API answers why the service is not there. A start that found the platform not ready, such as one on Android before an activity of the app was created, logs nothing and runs again with the next engine.
void EpicOnlineServicesEngine::startClient() {
    logging = this;
    std::string reason;
    const auto warn = [this](std::string_view message) { log(HAYLEN_CORE_LOG_LEVEL_WARNING, message); };
    if (!client.start(*settings, reason, &EpicOnlineServicesEngine::writeLog, warn) && client.hasStarted()) {
        log(HAYLEN_CORE_LOG_LEVEL_WARNING, reason);
    }
}

// The SDK writes its warnings and errors from its own threads too, and the log of the engine takes records from any thread.
void EOS_CALL EpicOnlineServicesEngine::writeLog(const EOS_LogMessage* message) {
    EpicOnlineServicesEngine* part = logging;
    if (part == nullptr || message == nullptr || message->Message == nullptr) {
        return;
    }

    const std::uint32_t level = message->Level <= EOS_ELogLevel::EOS_LOG_Error ? HAYLEN_CORE_LOG_LEVEL_ERROR : HAYLEN_CORE_LOG_LEVEL_WARNING;
    part->client.protect("The log of Epic Online Services", [&]() { part->log(level, "Epic Online Services: " + std::string(message->Message)); });
}

void EpicOnlineServicesEngine::log(std::uint32_t level, std::string_view message) const {
    HaylenCoreLogRecord record{};
    record.header.type = HAYLEN_CORE_LOG_RECORD_TYPE;
    record.level = level;
    record.message = Contract::text(message);
    static_cast<const HaylenCoreLogTable*>(logs.table)->write(logs.self, &record, nullptr);
}

} // namespace epic_online_services_plugin
