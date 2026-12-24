#pragma once

#include <cstdint>
#include <string>

#include "LobbyData.hpp"
#include "SteamClient.hpp"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractCallback.hpp"

namespace steam_plugin {

// A lobby of Steam that the user hosts or joins, which tells its holder through its events when the user entered it, when members join and leave, when its data or its owner changes and when Steam closes it. The engine holds it until it lets it go, and then the user leaves the lobby.
class SteamLobby final {
  public:
    static const HaylenNetLobbyTable kTable;

    SteamLobby(SteamClient& value, haylen::core::ContractCallback callback);
    SteamLobby(const SteamLobby&) = delete;
    SteamLobby& operator=(const SteamLobby&) = delete;

    void host(ELobbyType type, int maxMembers, LobbyData data);
    void join(CSteamID lobby);

  private:
    void enter();
    void listen();
    void report(std::uint32_t kind, CSteamID member = CSteamID(), const std::string& message = {});
    void checkOwner();
    [[nodiscard]] bool isThis(std::uint64_t lobby) const {
        return entered && lobby == id.ConvertToUint64();
    }

    static HaylenResult setData(void* self, HaylenVariant data, HaylenError* error);
    static void release(void* self);

    SteamClient& client;
    haylen::core::ContractCallback events;
    std::uint64_t group = 0;
    CSteamID id;
    CSteamID owner;
    LobbyData data;
    bool entered = false;
};

} // namespace steam_plugin
