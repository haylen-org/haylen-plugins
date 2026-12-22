#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string_view>

#include "EosBridge.hpp"
#include "EosClient.hpp"
#include "EosSession.hpp"
#include "EosSettings.hpp"
#include "haylen/contract/HaylenContract.h"

// The entry of the plugin, a plugin of the process scope, which the generated project of the app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_eos_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

namespace eos {

// The engine part of the plugin of Epic Online Services, a plugin of the process on Windows, Linux, macOS, iOS and Android. It starts the SDK once with the settings of its parameters, on the desktops and iOS before the window of the app opens, so the overlay of the service hooks the graphics of the app, and on Android with the first engine, once the Android part handed the SDK the first activity, and it adds a session to every engine of the process, which serves the Lua API, the network, the lobbies and the sign-in of the service.
class EosEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static constexpr std::string_view kId = "eos";

    static HaylenResult startProcess(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stopProcess(void* self);
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static void EOS_CALL writeLog(const EOS_LogMessage* message);

    void startClient();
    void log(std::uint32_t level, std::string_view message) const;

    static EosEngine instance;

    EosClient client;
    HaylenObject lifetimes{};
    HaylenObject logs{};
    HaylenObject parameters{};
    EosBridge::Services services{};
    std::array<HaylenServiceRequirement, 4> requirements{};
    std::optional<EosSettings> settings;
    std::unique_ptr<EosSession> session;
};

} // namespace eos
