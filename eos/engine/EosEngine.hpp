#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "EosBridge.hpp"
#include "EosClient.hpp"
#include "EosSession.hpp"
#include "haylen/contract/HaylenContract.h"

namespace eos {

// The engine part of the plugin of Epic Online Services, a plugin of the process on Windows, Linux, macOS, iOS and Android. It starts the SDK once, on the desktops and iOS before the window of the app opens, so the overlay of the service hooks the graphics of the app, and on Android with the first engine, once the Android part handed the SDK the first activity, and it adds a session to every engine of the process, which serves the Lua API, the network, the lobbies and the sign-in of the service.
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
    EosBridge::Services services{};
    std::array<HaylenServiceRequirement, 3> requirements{};
    std::unique_ptr<EosSession> session;
};

} // namespace eos
