#include "EosClient.hpp"

#include <array>
#include <filesystem>
#include <system_error>
#include <utility>

namespace epic_online_services_plugin {

bool EosClient::start(const EosSettings& value, std::string& failure, EOS_LogMessageFunc logger, Writer warning) {
    writer = std::move(warning);
    if (!EosSystem::isReady(failure)) {
        reason = failure;
        return false;
    }

    started = true;
    settings = value;
    module = EosModule::load(failure);
    if (module == nullptr) {
        reason = failure;
        return false;
    }

    const std::string missing = api.load(*module);
    if (!missing.empty()) {
        reason = "The library of Epic Online Services of the app lacks the function \"" + missing + "\". Build the app again with the newest SDK of Epic Online Services.";
        failure = reason;
        return false;
    }

    system.prepare();
    EOS_InitializeOptions initialize{};
    initialize.ApiVersion = EOS_INITIALIZE_API_LATEST;
    initialize.ProductName = settings.productName.c_str();
    initialize.ProductVersion = settings.productVersion.c_str();
    initialize.SystemInitializeOptions = const_cast<void*>(system.getInitializeOptions());
    const EOS_EResult initialized = api.initialize(&initialize);
    if (initialized != EOS_EResult::EOS_Success) {
        reason = "Epic Online Services did not start: " + describe(initialized) + ".";
        failure = reason;
        return false;
    }

    api.loggingSetCallback(logger);
    api.loggingSetLogLevel(EOS_ELogCategory::EOS_LC_ALL_CATEGORIES, EOS_ELogLevel::EOS_LOG_Warning);

    std::error_code ignored;
    std::filesystem::create_directories(system.getCacheDirectory(), ignored);
    EOS_Platform_Options options{};
    options.ApiVersion = EOS_PLATFORM_OPTIONS_API_LATEST;
    options.ProductId = settings.productId.c_str();
    options.SandboxId = settings.sandboxId.c_str();
    options.DeploymentId = settings.deploymentId.c_str();
    options.ClientCredentials.ClientId = settings.clientId.c_str();
    options.ClientCredentials.ClientSecret = settings.clientSecret.c_str();
    options.bIsServer = EOS_FALSE;
    options.CacheDirectory = system.getCacheDirectory().empty() ? nullptr : system.getCacheDirectory().c_str();
    platform = api.platformCreate(&options);
    if (platform == nullptr) {
        api.shutdown();
        reason = "Epic Online Services did not create the platform of the product. Check the parameters of the plugin \"epic-online-services\" in \"haylen.json\" against the Developer Portal of Epic.";
        failure = reason;
        return false;
    }

    interfaces.auth = api.platformGetAuthInterface(platform);
    interfaces.connect = api.platformGetConnectInterface(platform);
    interfaces.p2p = api.platformGetP2pInterface(platform);
    interfaces.lobby = api.platformGetLobbyInterface(platform);
    interfaces.achievements = api.platformGetAchievementsInterface(platform);
    interfaces.stats = api.platformGetStatsInterface(platform);
    interfaces.leaderboards = api.platformGetLeaderboardsInterface(platform);
    interfaces.ui = api.platformGetUiInterface(platform);
    interfaces.userInfo = api.platformGetUserInfoInterface(platform);
    if (system.reportsStatus()) {
        api.platformSetNetworkStatus(platform, EOS_ENetworkStatus::EOS_NS_Online);
    }
    return true;
}

void EosClient::refuse(std::string failure) {
    reason = std::move(failure);
    started = true;
}

// The SDK cancels every call that still waits as its platform is released, and it never starts again in the same process.
void EosClient::shutdown() {
    if (platform == nullptr) {
        return;
    }

    for (auto& [data, pending] : pendings) {
        pending->completion = nullptr;
    }
    api.platformRelease(std::exchange(platform, nullptr));
    api.shutdown();
    pendings.clear();
    user = {};
}

void EosClient::tick() {
    if (platform != nullptr) {
        api.platformTick(platform);
    }
}

std::uint64_t EosClient::createGroup() {
    return nextGroup++;
}

// The SDK still calls back for a forgotten wait, so the wait stays until then with no completion.
void EosClient::forget(std::uint64_t group) {
    for (auto& [data, pending] : pendings) {
        if (pending->group == group) {
            pending->completion = nullptr;
        }
    }
}

std::string EosClient::toText(EOS_ProductUserId id) const {
    if (id == nullptr || api.productUserIdIsValid(id) == EOS_FALSE) {
        return {};
    }

    std::array<char, EOS_PRODUCTUSERID_MAX_LENGTH + 1> buffer{};
    auto length = static_cast<std::int32_t>(buffer.size());
    if (api.productUserIdToString(id, buffer.data(), &length) != EOS_EResult::EOS_Success) {
        return {};
    }

    return buffer.data();
}

EOS_ProductUserId EosClient::fromText(const std::string& text) const {
    EOS_ProductUserId id = api.productUserIdFromString(text.c_str());
    return api.productUserIdIsValid(id) == EOS_TRUE ? id : nullptr;
}

std::string EosClient::describe(EOS_EResult result) const {
    return api.resultToString(result);
}

void EosClient::finish(void* data, const void* info) {
    const auto found = pendings.find(data);
    if (found == pendings.end()) {
        return;
    }

    const std::unique_ptr<Pending> pending = std::move(found->second);
    pendings.erase(found);
    if (pending->completion) {
        protect("A call of Epic Online Services", [&]() { pending->completion(info); });
    }
}

void EosClient::warn(const std::string& message) const noexcept {
    if (writer) {
        writer(message);
    }
}

} // namespace epic_online_services_plugin
