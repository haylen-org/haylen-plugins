#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <optional>
#include <string_view>

#include "EosClient.hpp"
#include "EosSession.hpp"
#include "EosSettings.hpp"
#include "EpicOnlineServicesBridge.hpp"
#include "haylen/contract/HaylenContract.h"

// The entry of the plugin, a plugin of the process scope, which the generated project of the app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_epic_online_services_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

namespace epic_online_services_plugin {

// The engine part of the plugin of Epic Online Services, a plugin of the process on Windows, Linux, macOS, iOS and Android. It starts the SDK once with the settings of its parameters, on the desktops and iOS before the window of the app opens, so the overlay of the service hooks the graphics of the app, and on Android with the first engine, once the Android part handed the SDK the first activity, and it adds a session to every engine of the process, which serves the Lua API, the network, the lobbies and the sign-in of the service.
class EpicOnlineServicesEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static constexpr std::string_view kId = "epic-online-services";

    static HaylenResult startProcess(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stopProcess(void* self);
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static void release(void* self);
    static void EOS_CALL writeLog(const EOS_LogMessage* message);

    void startClient();
    void log(std::uint32_t level, std::string_view message) const;

    // The part whose log takes the messages of the SDK, which hands its log function no object.
    static inline std::atomic<EpicOnlineServicesEngine*> logging = nullptr;

    EosClient client;
    HaylenObject lifetimes{};
    HaylenObject logs{};
    HaylenObject parameters{};
    EpicOnlineServicesBridge::Services services{};
    std::array<HaylenServiceRequirement, 7> requirements{};
    std::optional<EosSettings> settings;
    EosSession::Registries registries;
    std::unique_ptr<EosSession> session;
};

} // namespace epic_online_services_plugin
