#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "LobbyData.hpp"
#include "SteamClient.hpp"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractCallback.hpp"

namespace steam_plugin {

// A lobby of Steam that the user hosts or joins, which tells its holder through its events when the user entered it, when members join and leave, when its data, the data of a member, its lock or its owner changes and when Steam closes it. The engine holds it until it lets it go, and then the user leaves the lobby.
class SteamLobby final {
  public:
    static const HaylenNetLobbyTable kTable;

    // The lobby that the user hosts, with the data of the user in it and the version of the app, whose players alone meet.
    struct Hosting {
        ELobbyType type = k_ELobbyTypePublic;
        int maxMembers = 0;
        LobbyData data;
        LobbyData memberData;
        std::string version;
    };

    SteamLobby(SteamClient& value, haylen::core::ContractCallback callback);
    SteamLobby(const SteamLobby&) = delete;
    SteamLobby& operator=(const SteamLobby&) = delete;

    void host(Hosting options);
    void join(CSteamID lobby, LobbyData memberValues, std::string appVersion);

    // Joins a lobby that the filter finds, one after the other, and hosts the one of the options when none takes the user.
    void joinOrHost(const LobbyData& filter, Hosting options);

  private:
    // Why the user did not enter a lobby.
    struct Refusal {
        std::uint32_t code = HAYLEN_NET_FAILURE_CODE_FAILED;
        std::string message;
    };

    void create();
    void check(CSteamID lobby);
    void ask(CSteamID lobby);
    void refuse(Refusal refusal);
    void tryNext();
    void enter();
    void listen();
    void report(std::uint32_t kind, CSteamID member = CSteamID()) {
        report(kind, member, Refusal{});
    }

    void report(std::uint32_t kind, CSteamID member, const Refusal& refusal);
    [[nodiscard]] static Refusal describe(std::uint32_t response);
    [[nodiscard]] CSteamID getUser() const;
    [[nodiscard]] LobbyData loadMember(CSteamID member) const;
    [[nodiscard]] bool isLocked(CSteamID lobby) const;
    [[nodiscard]] HaylenResult checkOwnership(std::string_view denied, HaylenError* error) const;
    [[nodiscard]] std::optional<CSteamID> findMember(std::string_view member) const;
    void checkOwner();
    [[nodiscard]] bool isThis(std::uint64_t lobby) const {
        return entered && lobby == id.ConvertToUint64();
    }

    static HaylenResult replaceData(void* self, HaylenVariant data, HaylenError* error);
    static HaylenResult replaceMemberData(void* self, HaylenVariant data, HaylenError* error);
    static HaylenResult removeMember(void* self, HaylenString member, HaylenError* error);
    static HaylenResult transferOwnership(void* self, HaylenString member, HaylenError* error);
    static HaylenResult setLocked(void* self, bool locked, HaylenError* error);
    static void release(void* self);

    SteamClient& client;
    haylen::core::ContractCallback events;
    std::uint64_t group = 0;
    CSteamID id;
    CSteamID owner;
    CSteamID asked;
    LobbyData data;
    LobbyData memberData;
    // The data of each member that the holder heard last, since Steam tells of a member that joined and of its data one after the other.
    std::map<std::uint64_t, LobbyData> told;
    std::string version;
    std::optional<Hosting> hosting;
    std::vector<CSteamID> candidates;
    bool checking = false;
    bool searching = false;
    bool locked = false;
    bool entered = false;
};

} // namespace steam_plugin
