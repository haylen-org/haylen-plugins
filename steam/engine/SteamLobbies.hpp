#pragma once

#include <cstdint>

#include "SteamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"

namespace steam_plugin {

// The matchmaker `steam.Lobbies`, which hosts, joins and finds the lobbies of Steam for the app, so the players of a match meet through Steam and its overlay invites friends into them. A lobby of Steam has no code to share, so a player joins one by its id, from a search, an invitation or the event `lobbyJoinRequested` of the plugin.
class SteamLobbies final {
  public:
    static const HaylenNetMatchmakerTable kTable;

    SteamLobbies(SteamClient& value, std::uint64_t owner) : client(value), group(owner) {}

  private:
    [[nodiscard]] static ELobbyType readVisibility(std::uint32_t visibility);

    static HaylenResult hostLobby(void* self, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error);
    static HaylenResult joinLobby(void* self, HaylenString lobby, HaylenCallback events, HaylenObject* result, HaylenError* error);
    static HaylenResult findLobbies(void* self, HaylenVariant filter, HaylenCallback done, HaylenError* error);

    SteamClient& client;
    std::uint64_t group = 0;
};

} // namespace steam_plugin
