#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "SteamBridge.hpp"
#include "SteamClient.hpp"
#include "SteamKeyboard.hpp"
#include "SteamSession.hpp"
#include "haylen/contract/HaylenContract.h"

namespace steam {

// The engine part of the Steam plugin, a plugin of the process on Windows, Linux and macOS. It starts the Steam API once, before the window of the app opens, so the overlay of Steam hooks the graphics of the app, and asks Steam to start the app again through itself when Steam did not start it. It wraps the text input of the platform for the floating keyboard of Steam, and adds a session to every engine of the process, which serves the Lua API and the network of Steam.
class SteamEngine final {
  public:
    static HaylenResult define(HaylenPluginDefinition* definition);

  private:
    static constexpr std::string_view kId = "steam";

    static HaylenResult startProcess(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stopProcess(void* self);
    static HaylenResult start(void* self, const HaylenKernel* kernel, HaylenError* error);
    static void stop(void* self);

    void log(std::uint32_t level, std::string_view message) const;

    static SteamEngine instance;

    SteamClient client;
    SteamKeyboard keyboard{client};
    HaylenObject lifetimes{};
    HaylenObject process{};
    HaylenObject logs{};
    SteamBridge::Services services{};
    std::array<HaylenServiceRequirement, 4> requirements{};
    std::array<HaylenServiceProvision, 1> provisions{};
    std::unique_ptr<SteamSession> session;
};

} // namespace steam
