#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "SteamAccount.hpp"
#include "SteamApps.hpp"
#include "SteamBridge.hpp"
#include "SteamClient.hpp"
#include "SteamCloud.hpp"
#include "SteamInput.hpp"
#include "SteamKeyboard.hpp"
#include "SteamLobbies.hpp"
#include "SteamNetwork.hpp"
#include "SteamOverlay.hpp"
#include "SteamStats.hpp"
#include "SteamWorkshop.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace steam_plugin {

// What the plugin adds to one engine of the app: the handlers of the Lua API, the hook that dispatches the callbacks of Steam at the start of every frame, the network of Steam, Steam Input and the mounts of the Workshop, all under one owner that ends with the engine, so a restart of the app adds them again to the next engine.
class SteamSession final {
  public:
    // The registries of the network of the engine, each empty in an app without the network context.
    struct Registries {
        HaylenObject transports{};
        HaylenObject matchmakers{};
        HaylenObject authenticators{};
    };

    SteamSession(SteamClient& value, SteamKeyboard& input, SteamBridge events);
    SteamSession(const SteamSession&) = delete;
    SteamSession& operator=(const SteamSession&) = delete;
    ~SteamSession();

    HaylenResult start(const HaylenKernel* kernel, HaylenObject lifetimeService, const Registries& registries, HaylenError* error);

  private:
    static const HaylenPlatformBridgeHandlerTable kHandlerTable;
    static const HaylenCoreStageHookTable kHookTable;

    [[nodiscard]] static HaylenObject find(const HaylenKernel* kernel, std::string_view service);
    [[nodiscard]] std::vector<std::string> getMethods() const;
    HaylenResult addHandlers(const HaylenKernel* kernel, HaylenError* error);
    HaylenResult addHook(const HaylenKernel* kernel, HaylenError* error);
    HaylenResult addNetwork(const Registries& registries, HaylenError* error);
    void handle(const HaylenPlatformNativeCallsCall& call);

    static HaylenResult call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    static void cancel(void* self, uint64_t id);
    static HaylenResult run(void* self, const HaylenCoreStageHookContext* context, HaylenError* error);

    SteamClient& client;
    SteamKeyboard& keyboard;
    SteamBridge bridge;
    HaylenObject lifetimes{};
    HaylenObject frames{};
    HaylenOwner owner = 0;
    std::uint64_t group = 0;
    std::unique_ptr<SteamApps> apps;
    std::unique_ptr<SteamOverlay> overlay;
    std::unique_ptr<SteamStats> stats;
    std::unique_ptr<SteamCloud> cloud;
    std::unique_ptr<SteamWorkshop> workshop;
    std::unique_ptr<SteamInput> input;
    std::unique_ptr<SteamNetwork> network;
    std::unique_ptr<SteamLobbies> lobbies;
    std::unique_ptr<SteamAccount> account;
};

} // namespace steam_plugin
