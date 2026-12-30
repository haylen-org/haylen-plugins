#include "SteamSession.hpp"

#include <algorithm>
#include <exception>
#include <span>
#include <stdexcept>
#include <utility>

#include "Contract.hpp"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/contract/c/HaylenNet.h"

namespace steam_plugin {

const HaylenPlatformBridgeHandlerTable SteamSession::kHandlerTable{&SteamSession::call, &SteamSession::cancel};
const HaylenCoreStageHookTable SteamSession::kHookTable{&SteamSession::run};

SteamSession::SteamSession(SteamClient& value, SteamKeyboard& input, SteamBridge events) : client(value), keyboard(input), bridge(events), group(value.createGroup()) {}

// Steam Input removes its sources first, and the end of the owner then removes everything else that the engine holds of the session.
SteamSession::~SteamSession() {
    client.forget(group);
    input.reset();
    if (owner != 0) {
        static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->end(lifetimes.self, std::exchange(owner, 0));
    }
}

HaylenResult SteamSession::start(const HaylenKernel* kernel, HaylenObject lifetimeService, const Registries& registries, HaylenError* error) {
    lifetimes = lifetimeService;
    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    const HaylenResult created = static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->create(lifetimes.self, &options, &owner, error);
    if (created != HAYLEN_RESULT_OK) {
        return created;
    }

    apps = std::make_unique<SteamApps>(client, keyboard);
    overlay = std::make_unique<SteamOverlay>(client, bridge, group);
    stats = std::make_unique<SteamStats>(client, group);
    cloud = std::make_unique<SteamCloud>(client, group);
    workshop = std::make_unique<SteamWorkshop>(client, bridge, group, SteamWorkshop::Services{find(kernel, HAYLEN_IO_MOUNTS_SERVICE), owner});
    input = std::make_unique<SteamInput>(client, SteamInput::Services{find(kernel, HAYLEN_INPUT_ACTION_SOURCES_SERVICE), owner});
    network = std::make_unique<SteamNetwork>(client);
    lobbies = std::make_unique<SteamLobbies>(client, group);
    account = std::make_unique<SteamAccount>(client, group);
    const HaylenResult joined = addNetwork(registries, error);
    if (joined != HAYLEN_RESULT_OK) {
        return joined;
    }

    const HaylenResult hooked = addHook(kernel, error);
    return hooked == HAYLEN_RESULT_OK ? addHandlers(kernel, error) : hooked;
}

// A service that no plugin of the engine provides answers an empty object, and the part that needs it then answers its calls with the reason.
HaylenObject SteamSession::find(const HaylenKernel* kernel, std::string_view service) {
    HaylenObject found{};
    if (kernel->findService(kernel->self, Contract::text(service), &found, nullptr) != HAYLEN_RESULT_OK) {
        return {};
    }

    return found;
}

std::vector<std::string> SteamSession::getMethods() const {
    std::vector<std::string> methods;
    const auto add = [&methods](std::span<const std::string_view> names) {
        for (const std::string_view name : names) {
            methods.push_back("steam." + std::string(name));
        }
    };
    add(SteamApps::kMethods);
    add(SteamOverlay::kMethods);
    add(SteamStats::kMethods);
    add(SteamCloud::kMethods);
    add(SteamWorkshop::kMethods);
    add(SteamInput::kMethods);
    return methods;
}

HaylenResult SteamSession::addHandlers(const HaylenKernel* kernel, HaylenError* error) {
    const HaylenObject handlers = find(kernel, HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE);
    if (handlers.table == nullptr) {
        return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The engine of the app has no handlers of native calls, so the Lua API of Steam cannot run.");
    }

    const auto* table = static_cast<const HaylenPlatformBridgeHandlersTable*>(handlers.table);
    for (const std::string& method : getMethods()) {
        HaylenHandle handle = 0;
        const HaylenResult added = table->add(handlers.self, Contract::text(method), {&kHandlerTable, this}, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    return HAYLEN_RESULT_OK;
}

// The callbacks of Steam run at the start of every frame, also in an app that redraws only on change, before the input of the frame reads the controllers of Steam Input.
HaylenResult SteamSession::addHook(const HaylenKernel* kernel, HaylenError* error) {
    frames = find(kernel, HAYLEN_CORE_FRAMES_SERVICE);
    const HaylenObject hooks = find(kernel, HAYLEN_CORE_STAGE_HOOKS_SERVICE);
    if (hooks.table == nullptr || frames.table == nullptr) {
        return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The engine of the app has no hooks of the frame, so the callbacks of Steam cannot run.");
    }

    HaylenCoreStageHooksPlacement placement{};
    placement.header.type = HAYLEN_CORE_STAGE_HOOKS_PLACEMENT_TYPE;
    placement.plugin = Contract::text("steam");
    HaylenHandle handle = 0;
    return static_cast<const HaylenCoreStageHooksTable*>(hooks.table)->add(hooks.self, Contract::text("haylen.stage.platform"), &placement, {&kHookTable, this}, owner, &handle, error);
}

// An engine without the network context takes none of the network of Steam, and the rest of the plugin still runs. A registry that refuses a part of it stops the app with the reason, which would otherwise find no match and not know why.
HaylenResult SteamSession::addNetwork(const Registries& registries, HaylenError* error) {
    HaylenHandle handle = 0;
    if (registries.transports.table != nullptr) {
        const HaylenResult added = static_cast<const HaylenNetTransportsTable*>(registries.transports.table)->add(registries.transports.self, Contract::text("steam.Network"), {&SteamNetwork::kTable, network.get()}, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    if (registries.matchmakers.table != nullptr) {
        const HaylenResult added = static_cast<const HaylenNetMatchmakersTable*>(registries.matchmakers.table)->add(registries.matchmakers.self, Contract::text("steam.Lobbies"), {&SteamLobbies::kTable, lobbies.get()}, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    if (registries.authenticators.table != nullptr) {
        const HaylenResult added = static_cast<const HaylenNetAuthenticatorsTable*>(registries.authenticators.table)->add(registries.authenticators.self, Contract::text("steam.Account"), {&SteamAccount::kTable, account.get()}, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    return HAYLEN_RESULT_OK;
}

// A call that Steam cannot serve answers with the reason, and a value that the plugin cannot read answers as an invalid call.
void SteamSession::handle(const HaylenPlatformNativeCallsCall& call) {
    std::string_view method(call.method.data, call.method.size);
    method.remove_prefix(method.find('.') + 1);
    const nlohmann::json parsed = nlohmann::json::parse(std::string_view(call.params.data, call.params.size), nullptr, false);
    const nlohmann::json params = parsed.is_object() ? parsed : nlohmann::json::object();
    const SteamReply reply(bridge, call.id);
    const auto in = [method](std::span<const std::string_view> names) { return std::ranges::find(names, method) != names.end(); };

    if (!client.isRunning() && method != "status" && method != "setFloatingKeyboard") {
        reply.reject("unsupported", client.getReason());
        return;
    }

    try {
        if (in(SteamApps::kMethods)) {
            apps->run(method, params, reply);
        } else if (in(SteamOverlay::kMethods)) {
            overlay->run(method, params, reply);
        } else if (in(SteamStats::kMethods)) {
            stats->run(method, params, reply);
        } else if (in(SteamCloud::kMethods)) {
            cloud->run(method, params, std::span(call.buffers, call.buffersCount), reply);
        } else if (in(SteamWorkshop::kMethods)) {
            workshop->run(method, params, reply);
        } else if (in(SteamInput::kMethods)) {
            input->run(method, params, reply);
        }
    } catch (const nlohmann::json::exception&) {
        reply.reject("invalid", "The call \"" + std::string(method) + "\" of Steam received a value of the wrong kind. Check its arguments.");
    } catch (const std::logic_error&) {
        reply.reject("invalid", "The call \"" + std::string(method) + "\" of Steam received an id that is not a number. Pass the id that Steam gave as a text.");
    }
}

HaylenResult SteamSession::call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    auto* session = static_cast<SteamSession*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        session->handle(*call);
        return HAYLEN_RESULT_OK;
    });
}

void SteamSession::cancel(void*, uint64_t) {}

HaylenResult SteamSession::run(void* self, const HaylenCoreStageHookContext*, HaylenError* error) {
    auto* session = static_cast<SteamSession*>(self);
    if (!session->client.isRunning()) {
        return HAYLEN_RESULT_OK;
    }

    return Contract::guard(error, [&]() -> HaylenResult {
        session->client.dispatch();
        session->input->update();
        if (session->overlay->isOpen()) {
            static_cast<const HaylenCoreFramesTable*>(session->frames.table)->requestFrame(session->frames.self, session->owner, nullptr);
        }
        return HAYLEN_RESULT_OK;
    });
}

} // namespace steam_plugin
