#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "EosClient.hpp"
#include "EosLobby.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"

namespace epic_online_services_plugin {

// The matchmaker `epic-online-services.Lobbies`, which hosts, joins and finds the lobbies of Epic Online Services for the app once the user signed in, so the players of a match meet through the service and its overlay invites friends into them. A lobby has no code to share, so a player joins one by its id, from a search, an invitation or the event `lobbyJoinRequested` of the plugin.
class EosLobbies final {
  public:
    static const HaylenNetMatchmakerTable kTable;

    EosLobbies(EosClient& value, std::uint64_t owner) : client(value), group(owner) {}

  private:
    // The most lobbies that one search answers.
    static constexpr std::uint32_t kMaxResults = 100;

    [[nodiscard]] static EOS_ELobbyPermissionLevel readVisibility(std::uint32_t visibility);

    // Reads the lobby of the options, or answers the sentence that says why nobody can host it.
    [[nodiscard]] static std::optional<EosLobby::Hosting> readHosting(const HaylenNetMatchmakerLobbyOptions& options, std::string& failure);
    [[nodiscard]] HaylenResult check(HaylenError* error) const;

    static HaylenResult hostLobby(void* self, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error);
    static HaylenResult joinLobby(void* self, HaylenString lobby, HaylenCallback events, const HaylenNetMatchmakerJoinOptions* options, HaylenObject* result, HaylenError* error);
    static HaylenResult joinOrHostLobby(void* self, HaylenVariant filter, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error);
    static HaylenResult findLobbies(void* self, const HaylenNetMatchmakerSearchOptions* options, HaylenCallback done, HaylenError* error);

    EosClient& client;
    std::uint64_t group = 0;
};

} // namespace epic_online_services_plugin
