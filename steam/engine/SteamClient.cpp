#include "SteamClient.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <string_view>
#include <utility>

#include "Contract.hpp"

namespace steam_plugin {

SteamClient::Start SteamClient::start(const HaylenVariant& parameters, std::string& failure, Writer warning) {
    writer = std::move(warning);
    const std::optional<AppId_t> app = readAppId(parameters, failure);
    if (!app) {
        reason = failure;
        return Start::Unavailable;
    }

    module = SteamModule::load(failure);
    if (module == nullptr || !resolve()) {
        reason = failure.empty() ? "The Steam API library of the app is not one of the Steamworks SDK that the plugin was built with. Build the app again." : failure;
        failure = reason;
        return Start::Unavailable;
    }

    // A Debug run names the app to Steam through the variables of the Steamworks SDK, so Steam serves an app that it did not start, and every other run that Steam did not start goes through Steam again.
    if (SteamModule::getEnvironment("HAYLEN_STEAM_DEBUG_RUN") == "true") {
        const std::string named = std::to_string(*app);
        SteamModule::setEnvironment("SteamAppId", named);
        SteamModule::setEnvironment("SteamGameId", named);
    } else if (restart(*app)) {
        failure = "Steam starts the app again through itself, since it did not start it.";
        return Start::Relaunch;
    }

    SteamErrMsg message{};
    const std::string versions = getVersions();
    const ESteamAPIInitResult initialized = init(versions.c_str(), &message);
    if (initialized != k_ESteamAPIInitResult_OK) {
        reason = describe(initialized, message);
        failure = reason;
        return Start::Unavailable;
    }

    dispatchInit();
    pipe = getPipe();
    findInterfaces();
    interfaces.networking->InitRelayNetworkAccess();
    interfaces.networking->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_TimeoutInitial, kSessionMilliseconds);
    // The library reports the state of its connections to the Steam client for a diagnostics view from a thread of its own, and a report that meets the shutdown of the API ends the whole program.
    interfaces.networking->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_EnableDiagnosticsUI, 0);
    interfaces.input->Init(true);
    running = true;
    return Start::Running;
}

std::string SteamClient::describe(ESteamAPIInitResult code, std::string_view message) {
    if (code == k_ESteamAPIInitResult_VersionMismatch) {
        return "The Steam client of this machine is older than the app needs. Update Steam and start the app again.";
    }

    return "Steam did not start with the app. Start the Steam client, sign in with a user who owns the app and start the app from there, or run it with \"haylen app run\", which names the app to Steam. Steam said: \"" + std::string(message.substr(0, message.find_last_not_of(".\n ") + 1)) + "\".";
}

void SteamClient::shutdown() {
    if (!running) {
        return;
    }

    if (interfaces.input != nullptr) {
        interfaces.input->Shutdown();
    }
    listeners.clear();
    waits.clear();
    running = false;
    shutdownApi();
}

AppId_t SteamClient::getAppId() const {
    return running ? interfaces.utils->GetAppID() : 0;
}

std::uint64_t SteamClient::createGroup() {
    return nextGroup++;
}

void SteamClient::forget(std::uint64_t group) {
    std::erase_if(listeners, [group](const Listening& listening) { return listening.group == group; });
    std::erase_if(waits, [group](const auto& entry) { return entry.second.group == group; });
}

void SteamClient::listen(std::uint64_t group, int callback, Listener listener) {
    listeners.push_back({group, callback, std::move(listener)});
}

void SteamClient::await(std::uint64_t group, SteamAPICall_t call, int expected, Completion completion) {
    if (call == k_uAPICallInvalid) {
        completion(nullptr, true);
        return;
    }

    waits.insert_or_assign(call, Waiting{group, expected, std::move(completion)});
}

// Each callback is freed before the next one is taken, as the manual dispatch of the SDK requires.
void SteamClient::dispatch() {
    if (!running) {
        return;
    }

    runFrame(pipe);
    CallbackMsg_t message{};
    while (nextCallback(pipe, &message)) {
        if (message.m_iCallback == SteamAPICallCompleted_t::k_iCallback) {
            complete(*reinterpret_cast<const SteamAPICallCompleted_t*>(message.m_pubParam));
        } else {
            deliver(message.m_iCallback, message.m_pubParam);
        }
        freeCallback(pipe);
    }
}

// The tooling checks that the parameter is a whole number, and a Steam app id is above 0 and fits 32 bits.
std::optional<AppId_t> SteamClient::readAppId(const HaylenVariant& parameters, std::string& failure) {
    if (parameters.kind == HAYLEN_VARIANT_MAP) {
        const HaylenVariantMap& map = parameters.value.map;
        for (std::size_t index = 0; index < map.count; ++index) {
            const HaylenVariant& value = map.values[index];
            if (Contract::view(map.keys[index]) == "appId" && value.kind == HAYLEN_VARIANT_INTEGER && value.value.integer > 0 && value.value.integer <= std::numeric_limits<AppId_t>::max()) {
                return static_cast<AppId_t>(value.value.integer);
            }
        }
    }

    failure = "The parameter \"appId\" of the plugin \"steam\" holds no Steam app id. Give it the app id that Steamworks shows on the page of the app, a whole number such as 480, in \"haylen.json\".";
    return std::nullopt;
}

bool SteamClient::resolve() {
    init = module->get<InitFunction>("SteamInternal_SteamAPI_Init");
    restart = module->get<RestartFunction>("SteamAPI_RestartAppIfNecessary");
    shutdownApi = module->get<ShutdownFunction>("SteamAPI_Shutdown");
    getUser = module->get<UserFunction>("SteamAPI_GetHSteamUser");
    getPipe = module->get<PipeFunction>("SteamAPI_GetHSteamPipe");
    findInterface = module->get<InterfaceFunction>("SteamInternal_FindOrCreateUserInterface");
    dispatchInit = module->get<DispatchInitFunction>("SteamAPI_ManualDispatch_Init");
    runFrame = module->get<RunFrameFunction>("SteamAPI_ManualDispatch_RunFrame");
    nextCallback = module->get<NextCallbackFunction>("SteamAPI_ManualDispatch_GetNextCallback");
    freeCallback = module->get<FreeCallbackFunction>("SteamAPI_ManualDispatch_FreeLastCallback");
    callResult = module->get<CallResultFunction>("SteamAPI_ManualDispatch_GetAPICallResult");
    return init != nullptr && restart != nullptr && shutdownApi != nullptr && getUser != nullptr && getPipe != nullptr && findInterface != nullptr && dispatchInit != nullptr && runFrame != nullptr && nextCallback != nullptr && freeCallback != nullptr && callResult != nullptr;
}

// The start of the API checks that the client of Steam serves every version of an interface that the plugin uses, each ended by a zero and the list by another.
std::string SteamClient::getVersions() {
    const std::vector<std::string_view> versions{
        STEAMUSER_INTERFACE_VERSION, STEAMFRIENDS_INTERFACE_VERSION, STEAMUTILS_INTERFACE_VERSION, STEAMAPPS_INTERFACE_VERSION, STEAMUSERSTATS_INTERFACE_VERSION, STEAMREMOTESTORAGE_INTERFACE_VERSION, STEAMUGC_INTERFACE_VERSION, STEAMMATCHMAKING_INTERFACE_VERSION, STEAMNETWORKINGMESSAGES_INTERFACE_VERSION, STEAMNETWORKINGUTILS_INTERFACE_VERSION, STEAMINPUT_INTERFACE_VERSION,
    };
    std::string list;
    for (const std::string_view version : versions) {
        list.append(version);
        list.push_back('\0');
    }

    list.push_back('\0');
    return list;
}

// The interfaces of the utilities serve no user, so their accessors in the SDK find them for the user 0.
void SteamClient::findInterfaces() {
    const HSteamUser user = getUser();
    interfaces.user = static_cast<ISteamUser*>(findInterface(user, STEAMUSER_INTERFACE_VERSION));
    interfaces.friends = static_cast<ISteamFriends*>(findInterface(user, STEAMFRIENDS_INTERFACE_VERSION));
    interfaces.utils = static_cast<ISteamUtils*>(findInterface(0, STEAMUTILS_INTERFACE_VERSION));
    interfaces.apps = static_cast<ISteamApps*>(findInterface(user, STEAMAPPS_INTERFACE_VERSION));
    interfaces.stats = static_cast<ISteamUserStats*>(findInterface(user, STEAMUSERSTATS_INTERFACE_VERSION));
    interfaces.storage = static_cast<ISteamRemoteStorage*>(findInterface(user, STEAMREMOTESTORAGE_INTERFACE_VERSION));
    interfaces.workshop = static_cast<ISteamUGC*>(findInterface(user, STEAMUGC_INTERFACE_VERSION));
    interfaces.matchmaking = static_cast<ISteamMatchmaking*>(findInterface(user, STEAMMATCHMAKING_INTERFACE_VERSION));
    interfaces.messages = static_cast<ISteamNetworkingMessages*>(findInterface(user, STEAMNETWORKINGMESSAGES_INTERFACE_VERSION));
    interfaces.networking = static_cast<ISteamNetworkingUtils*>(findInterface(0, STEAMNETWORKINGUTILS_INTERFACE_VERSION));
    interfaces.input = static_cast<ISteamInput*>(findInterface(user, STEAMINPUT_INTERFACE_VERSION));
}

void SteamClient::complete(const SteamAPICallCompleted_t& completed) {
    auto found = waits.find(completed.m_hAsyncCall);
    if (found == waits.end()) {
        return;
    }

    Waiting waiting = std::move(found->second);
    waits.erase(found);
    result.assign(completed.m_cubParam, 0);
    bool failed = false;
    const bool read = callResult(pipe, completed.m_hAsyncCall, result.data(), static_cast<int>(result.size()), waiting.expected, &failed);
    protect("A call of Steam", [&]() { waiting.completion(read ? result.data() : nullptr, failed || !read); });
}

// The listeners of the callback run from a copy, since a listener may listen or forget while it runs.
void SteamClient::deliver(int callback, const void* data) {
    delivering.clear();
    std::ranges::copy_if(listeners, std::back_inserter(delivering), [callback](const Listening& listening) { return listening.callback == callback; });
    for (const Listening& listening : delivering) {
        protect("A callback of Steam", [&]() { listening.listener(data); });
    }
}

} // namespace steam_plugin
