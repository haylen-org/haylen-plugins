#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "SteamBridge.hpp"
#include "SteamClient.hpp"
#include "SteamKeyboard.hpp"
#include "SteamSession.hpp"
#include "haylen/contract/HaylenContract.h"

// The entry of the plugin, a plugin of the process scope, which the generated project of the app lists and the players find in the library by its C name.
extern "C" HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_steam_process(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

namespace steam_plugin {

// The engine part of the Steam plugin, a plugin of the process on Windows, Linux and macOS. It starts the Steam API once, before the window of the app opens, for the app id of its parameters, so the overlay of Steam hooks the graphics of the app, and asks Steam to start the app again through itself when Steam did not start it. It wraps the text input of the platform for the floating keyboard of Steam, and adds a session to every engine of the process, which serves the Lua API and the network of Steam.
class SteamEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static constexpr std::string_view kId = "steam";

    static HaylenResult startProcess(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stopProcess(void* self);
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);
    static void release(void* self);

    void log(std::uint32_t level, std::string_view message) const;

    SteamClient client;
    SteamKeyboard keyboard{client};
    HaylenObject lifetimes{};
    HaylenObject process{};
    HaylenObject logs{};
    HaylenObject parameters{};
    SteamBridge::Services services{};
    std::array<HaylenServiceRequirement, 8> requirements{};
    std::array<HaylenServiceProvision, 1> provisions{};
    SteamSession::Registries registries;
    std::unique_ptr<SteamSession> session;
};

} // namespace steam_plugin
