#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "EosAccount.hpp"
#include "EosClient.hpp"
#include "EosLobbies.hpp"
#include "EosNetwork.hpp"
#include "EosOverlay.hpp"
#include "EosReply.hpp"
#include "EosStats.hpp"
#include "EpicOnlineServicesBridge.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace epic_online_services_plugin {

// What the plugin adds to one engine of the app: the handlers of the Lua API, the hook that ticks the SDK at the start of every frame, the network, the lobbies and the sign-in of Epic Online Services and the listeners that tell the SDK when the app goes to the background or loses the network, all under one owner that ends with the engine, so a restart of the app adds them again to the next engine.
class EosSession final {
  public:
    static constexpr std::array<std::string_view, 2> kMethods{"status", "forgetSignIn"};

    // The registries of the network of the engine, each empty in an app without the network context.
    struct Registries {
        HaylenObject transports{};
        HaylenObject matchmakers{};
        HaylenObject authenticators{};
    };

    EosSession(EosClient& value, EpicOnlineServicesBridge events);
    EosSession(const EosSession&) = delete;
    EosSession& operator=(const EosSession&) = delete;
    ~EosSession();

    HaylenResult start(const HaylenKernel* kernel, HaylenObject lifetimeService, const Registries& registries, HaylenError* error);

  private:
    // The events of the engine that the SDK of a phone or a tablet hears.
    enum class Lifecycle { Background, Active, Online, Offline };

    struct Listener {
        EosSession* session = nullptr;
        Lifecycle event = Lifecycle::Active;
    };

    [[nodiscard]] static HaylenObject find(const HaylenKernel* kernel, std::string_view service);
    [[nodiscard]] std::vector<std::string> getMethods() const;
    HaylenResult addHandlers(const HaylenKernel* kernel, HaylenError* error);
    HaylenResult addHook(const HaylenKernel* kernel, HaylenError* error);
    HaylenResult addNetwork(const Registries& registries, HaylenError* error);
    void addLifecycle(const HaylenKernel* kernel);
    void handle(const HaylenPlatformNativeCallsCall& call);
    void run(std::string_view method, const nlohmann::json& params, const EosReply& reply);
    void hear(Lifecycle event);

    static HaylenResult call(void* self, const HaylenPlatformNativeCallsCall* call, HaylenError* error);
    static void cancel(void* self, uint64_t id);
    static HaylenResult tick(void* self, const HaylenCoreStageHookContext* context, HaylenError* error);
    static HaylenResult invoke(void* user, const HaylenStruct* arguments, HaylenError* error);

    static const HaylenPlatformBridgeHandlerTable kHandlerTable;
    static const HaylenCoreStageHookTable kHookTable;

    EosClient& client;
    EpicOnlineServicesBridge bridge;
    HaylenObject lifetimes{};
    HaylenObject frames{};
    HaylenOwner owner = 0;
    std::uint64_t group = 0;
    std::array<Listener, 4> listeners{};
    std::unique_ptr<EosOverlay> overlay;
    std::unique_ptr<EosStats> stats;
    std::unique_ptr<EosNetwork> network;
    std::unique_ptr<EosLobbies> lobbies;
    std::unique_ptr<EosAccount> account;
};

} // namespace epic_online_services_plugin
