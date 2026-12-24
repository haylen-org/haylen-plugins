#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "SteamClient.hpp"
#include "SteamReply.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"

namespace steam_plugin {

// Steam Input as a source of the actions of the app: an action of the app that the app binds to an action of the action manifest of Steam reads its value from the controllers that Steam Input serves, in place of the gamepad bindings of the action map, so the user moves it to any button in the configurator of Steam while its keys and mouse bindings still read.
class SteamInput final {
  public:
    using Json = nlohmann::json;

    static constexpr std::array<std::string_view, 5> kMethods{"bindAction", "unbindAction", "activateActionSet", "showBindingPanel", "actionOrigins"};

    // The services of the engine that the sources need.
    struct Services {
        HaylenObject sources{};
        HaylenOwner owner = 0;
    };

    SteamInput(SteamClient& value, const Services& found) : client(value), services(found) {}
    SteamInput(const SteamInput&) = delete;
    SteamInput& operator=(const SteamInput&) = delete;
    ~SteamInput();

    void run(std::string_view method, const Json& params, const SteamReply& reply);

    // Reads the controllers once for the frame, before the action map reads the sources.
    void update();

  private:
    // One action of the app that reads an action of Steam, a button or a stick, from every controller.
    struct Binding {
        static const HaylenInputActionSourceTable kTable;

        SteamInput* input = nullptr;
        bool analog = false;
        InputDigitalActionHandle_t digital = 0;
        InputAnalogActionHandle_t stick = 0;
        HaylenHandle handle = 0;

        static HaylenResult read(void* self, HaylenInputActionSourceReading* result, HaylenError* error);
    };

    void bind(const Json& params, const SteamReply& reply);
    void unbind(const std::string& action);
    [[nodiscard]] Json getOrigins(const Json& params) const;

    SteamClient& client;
    Services services;
    std::map<std::string, std::unique_ptr<Binding>> bindings;
    std::array<InputHandle_t, STEAM_INPUT_MAX_COUNT> controllers{};
    int controllerCount = 0;
};

} // namespace steam_plugin
