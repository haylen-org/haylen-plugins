#include "EosSession.hpp"

#include <algorithm>
#include <span>
#include <utility>

#include "Contract.hpp"
#include "haylen/contract/c/HaylenNet.h"

namespace epic_online_services_plugin {

const HaylenPlatformBridgeHandlerTable EosSession::kHandlerTable{&EosSession::call, &EosSession::cancel};
const HaylenCoreStageHookTable EosSession::kHookTable{&EosSession::tick};

EosSession::EosSession(EosClient& value, EpicOnlineServicesBridge events) : client(value), bridge(events), group(value.createGroup()) {}

// The end of the owner removes everything that the engine holds of the session, and the parts then remove their notifications from the SDK.
EosSession::~EosSession() {
    client.forget(group);
    if (owner != 0) {
        static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->end(lifetimes.self, std::exchange(owner, 0));
    }
}

HaylenResult EosSession::start(const HaylenKernel* kernel, HaylenObject lifetimeService, const Registries& registries, HaylenError* error) {
    lifetimes = lifetimeService;
    HaylenCoreLifetimesOptions options{};
    options.header.type = HAYLEN_CORE_LIFETIMES_OPTIONS_TYPE;
    const HaylenResult created = static_cast<const HaylenCoreLifetimesTable*>(lifetimes.table)->create(lifetimes.self, &options, &owner, error);
    if (created != HAYLEN_RESULT_OK) {
        return created;
    }

    overlay = std::make_unique<EosOverlay>(client, bridge, group);
    stats = std::make_unique<EosStats>(client, group);
    network = std::make_unique<EosNetwork>(client);
    lobbies = std::make_unique<EosLobbies>(client, group);
    account = std::make_unique<EosAccount>(client, bridge);
    addLifecycle(kernel);
    const HaylenResult joined = addNetwork(registries, error);
    if (joined != HAYLEN_RESULT_OK) {
        return joined;
    }

    const HaylenResult hooked = addHook(kernel, error);
    return hooked == HAYLEN_RESULT_OK ? addHandlers(kernel, error) : hooked;
}

// A service that no plugin of the engine provides answers an empty object, and the part that needs it then goes without it.
HaylenObject EosSession::find(const HaylenKernel* kernel, std::string_view service) {
    HaylenObject found{};
    if (kernel->findService(kernel->self, Contract::text(service), &found, nullptr) != HAYLEN_RESULT_OK) {
        return {};
    }

    return found;
}

std::vector<std::string> EosSession::getMethods() const {
    std::vector<std::string> methods;
    const auto add = [&methods](std::span<const std::string_view> names) {
        for (const std::string_view name : names) {
            methods.push_back("epic-online-services." + std::string(name));
        }
    };
    add(kMethods);
    add(EosOverlay::kMethods);
    add(EosStats::kMethods);
    return methods;
}

HaylenResult EosSession::addHandlers(const HaylenKernel* kernel, HaylenError* error) {
    const HaylenObject handlers = find(kernel, HAYLEN_PLATFORM_BRIDGE_HANDLERS_SERVICE);
    if (handlers.table == nullptr) {
        return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The engine of the app has no handlers of native calls, so the Lua API of Epic Online Services cannot run.");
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

// The SDK runs its work and the completions of its calls at the start of every frame, also in an app that redraws only on change.
HaylenResult EosSession::addHook(const HaylenKernel* kernel, HaylenError* error) {
    frames = find(kernel, HAYLEN_CORE_FRAMES_SERVICE);
    const HaylenObject hooks = find(kernel, HAYLEN_CORE_STAGE_HOOKS_SERVICE);
    if (hooks.table == nullptr || frames.table == nullptr) {
        return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The engine of the app has no hooks of the frame, so Epic Online Services cannot run.");
    }

    HaylenCoreStageHooksPlacement placement{};
    placement.header.type = HAYLEN_CORE_STAGE_HOOKS_PLACEMENT_TYPE;
    placement.plugin = Contract::text("epic-online-services");
    HaylenHandle handle = 0;
    return static_cast<const HaylenCoreStageHooksTable*>(hooks.table)->add(hooks.self, Contract::text("haylen.stage.platform"), &placement, {&kHookTable, this}, owner, &handle, error);
}

// An engine without the network context takes none of the network of the service, and the rest of the plugin still runs. A registry that refuses a part of it stops the app with the reason, which would otherwise find no match and not know why.
HaylenResult EosSession::addNetwork(const Registries& registries, HaylenError* error) {
    HaylenHandle handle = 0;
    if (registries.transports.table != nullptr) {
        const HaylenResult added = static_cast<const HaylenNetTransportsTable*>(registries.transports.table)->add(registries.transports.self, Contract::text("epic-online-services.Network"), {&EosNetwork::kTable, network.get()}, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    if (registries.matchmakers.table != nullptr) {
        const HaylenResult added = static_cast<const HaylenNetMatchmakersTable*>(registries.matchmakers.table)->add(registries.matchmakers.self, Contract::text("epic-online-services.Lobbies"), {&EosLobbies::kTable, lobbies.get()}, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    if (registries.authenticators.table != nullptr) {
        const HaylenResult added = static_cast<const HaylenNetAuthenticatorsTable*>(registries.authenticators.table)->add(registries.authenticators.self, Contract::text("epic-online-services.Account"), {&EosAccount::kTable, account.get()}, owner, &handle, error);
        if (added != HAYLEN_RESULT_OK) {
            return added;
        }
    }

    return HAYLEN_RESULT_OK;
}

// The SDK of a phone or a tablet asks the app to say when it goes to the background and when the network comes and goes.
void EosSession::addLifecycle(const HaylenKernel* kernel) {
    const HaylenObject types = find(kernel, HAYLEN_CORE_TYPES_SERVICE);
    const HaylenObject events = find(kernel, HAYLEN_CORE_EVENTS_SERVICE);
    if (!client.isRunning() || !client.getSystem().reportsStatus() || types.table == nullptr || events.table == nullptr) {
        return;
    }

    constexpr std::array<std::pair<std::string_view, Lifecycle>, 4> kEvents{{
        {"AppBackground", Lifecycle::Background},
        {"AppActive", Lifecycle::Active},
        {"NetworkOnline", Lifecycle::Online},
        {"NetworkOffline", Lifecycle::Offline},
    }};
    const auto* typeTable = static_cast<const HaylenCoreTypesTable*>(types.table);
    const auto* eventTable = static_cast<const HaylenCoreEventsTable*>(events.table);
    for (std::size_t index = 0; index < kEvents.size(); ++index) {
        std::uint32_t type = 0;
        if (typeTable->find(types.self, Contract::text(kEvents[index].first), &type, nullptr) != HAYLEN_RESULT_OK) {
            continue;
        }

        listeners[index] = {this, kEvents[index].second};
        HaylenCoreEventsListenOptions options{};
        options.header.type = HAYLEN_CORE_EVENTS_LISTEN_OPTIONS_TYPE;
        options.owner = owner;
        eventTable->listen(events.self, type, {&EosSession::invoke, &listeners[index], nullptr}, &options, nullptr);
    }
}

// A call that the service cannot serve answers with the reason, and a value that the plugin cannot read answers as an invalid call.
void EosSession::handle(const HaylenPlatformNativeCallsCall& call) {
    std::string_view method(call.method.data, call.method.size);
    method.remove_prefix(method.find('.') + 1);
    const nlohmann::json parsed = nlohmann::json::parse(std::string_view(call.params.data, call.params.size), nullptr, false);
    const nlohmann::json params = parsed.is_object() ? parsed : nlohmann::json::object();
    const EosReply reply(bridge, call.id);
    if (!client.isRunning() && method != "status") {
        reply.reject("unsupported", client.getReason());
        return;
    }
    if (!client.isSignedIn() && method != "status" && method != "forgetSignIn") {
        reply.reject("denied", "Epic Online Services needs a user that signed in. Call \"epicOnlineServices.signInAsync\" first.");
        return;
    }

    const auto in = [method](std::span<const std::string_view> names) { return std::ranges::find(names, method) != names.end(); };
    try {
        if (in(kMethods)) {
            run(method, params, reply);
        } else if (in(EosOverlay::kMethods)) {
            overlay->run(method, params, reply);
        } else if (in(EosStats::kMethods)) {
            stats->run(method, params, reply);
        }
    } catch (const nlohmann::json::exception&) {
        reply.reject("invalid", "The call \"" + std::string(method) + "\" of Epic Online Services received a value of the wrong kind. Check its arguments.");
    }
}

// Forgetting the sign-in deletes the login of the Epic account that the SDK kept for the sign-in with "persistent".
void EosSession::run(std::string_view method, const nlohmann::json&, const EosReply& reply) {
    if (method == "status") {
        const EosClient::User& user = client.getUser();
        reply.resolve({
            {"running", client.isRunning()},
            {"reason", client.isRunning() ? "" : client.getReason()},
            {"signedIn", client.isSignedIn()},
            {"account", user.id},
            {"name", user.name},
            {"epicAccount", user.epic != nullptr},
        });
        return;
    }

    EOS_Auth_DeletePersistentAuthOptions options{};
    options.ApiVersion = EOS_AUTH_DELETEPERSISTENTAUTH_API_LATEST;
    options.RefreshToken = nullptr;
    // clang-format off
    void* pending = client.await<EOS_Auth_DeletePersistentAuthCallbackInfo>(group, [this, reply](const void* data) {
        const auto& deleted = *static_cast<const EOS_Auth_DeletePersistentAuthCallbackInfo*>(data);
        if (deleted.ResultCode != EOS_EResult::EOS_Success && deleted.ResultCode != EOS_EResult::EOS_NotFound) {
            reply.reject("failed", "Epic Online Services did not forget the sign-in: " + client.describe(deleted.ResultCode) + ".");
            return;
        }

        reply.resolve(true);
    });
    // clang-format on
    client.getApi().authDeletePersistentAuth(client.getInterfaces().auth, &options, pending, &EosClient::complete<EOS_Auth_DeletePersistentAuthCallbackInfo>);
}

void EosSession::hear(Lifecycle event) {
    const EosApi& api = client.getApi();
    switch (event) {
    case Lifecycle::Background:
        api.platformSetApplicationStatus(client.getPlatform(), EOS_EApplicationStatus::EOS_AS_BackgroundSuspended);
        break;
    case Lifecycle::Active:
        api.platformSetApplicationStatus(client.getPlatform(), EOS_EApplicationStatus::EOS_AS_Foreground);
        break;
    case Lifecycle::Online:
        api.platformSetNetworkStatus(client.getPlatform(), EOS_ENetworkStatus::EOS_NS_Online);
        break;
    case Lifecycle::Offline:
        api.platformSetNetworkStatus(client.getPlatform(), EOS_ENetworkStatus::EOS_NS_Offline);
        break;
    }
}

HaylenResult EosSession::call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error) {
    auto* session = static_cast<EosSession*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        session->handle(*call);
        return HAYLEN_RESULT_OK;
    });
}

void EosSession::cancel(void*, uint64_t) {}

// The overlay of the service draws over the app while it shows, so the app draws every frame under it.
HaylenResult EosSession::tick(void* self, const HaylenCoreStageHookContext*, HaylenError* error) {
    auto* session = static_cast<EosSession*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        session->client.tick();
        if (session->overlay->isVisible()) {
            static_cast<const HaylenCoreFramesTable*>(session->frames.table)->requestFrame(session->frames.self, session->owner, nullptr);
        }
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult EosSession::invoke(void* user, const HaylenStruct*, HaylenError* error) {
    return Contract::guard(error, [&]() -> HaylenResult {
        const auto* listener = static_cast<const Listener*>(user);
        listener->session->hear(listener->event);
        return HAYLEN_RESULT_OK;
    });
}

} // namespace epic_online_services_plugin
