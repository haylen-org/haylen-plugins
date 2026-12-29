#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "EosAttributes.hpp"
#include "EosClient.hpp"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractCallback.hpp"

namespace epic_online_services_plugin {

// A lobby of Epic Online Services that the user hosts or joins, which tells its holder through its events when the user entered it, when members join and leave, when its data, the data of a member, its lock or its owner changes and when the service closes it. Each member writes its name into an attribute of its own, so the events name the members that the services show only by id. The engine holds the lobby until it lets it go, and then the user leaves it.
class EosLobby final {
  public:
    static const HaylenNetLobbyTable kTable;

    // The member attribute that holds the name of each member.
    static constexpr const char* kNameKey = "haylen.name";

    // The lobby that the user hosts, with the data of the user in it and the version of the app, whose players alone meet.
    struct Hosting {
        EOS_ELobbyPermissionLevel permission = EOS_ELobbyPermissionLevel::EOS_LPL_PUBLICADVERTISED;
        std::uint32_t maxMembers = 0;
        EosAttributes data;
        EosAttributes memberData;
        std::string version;
    };

    EosLobby(EosClient& value, haylen::core::ContractCallback callback);
    EosLobby(const EosLobby&) = delete;
    EosLobby& operator=(const EosLobby&) = delete;

    void host(Hosting options);
    void join(const std::string& lobby, EosAttributes memberValues, std::string appVersion);

    // Joins a lobby that the filter finds, one after the other, and hosts the one of the options when none takes the user. Answers false when the SDK started no search.
    [[nodiscard]] bool joinOrHost(const EosAttributes& filter, Hosting options);

  private:
    // Why the user did not enter a lobby.
    struct Refusal {
        std::uint32_t code = HAYLEN_NET_FAILURE_CODE_FAILED;
        std::string message;
    };

    // The most lobbies that a player who takes any lobby tries before it hosts its own.
    static constexpr std::uint32_t kMaxCandidates = 20;

    using Write = std::function<void(const EosApi& api, EOS_HLobbyModification modification)>;

    void create();
    void check(const std::string& lobby);
    void ask(const std::string& lobby);
    void refuse(Refusal refusal);
    void tryNext();
    void enter();
    void leave();
    void listen();
    void forget();
    void update(const Write& write, std::function<void()> done);
    void writeMember(const EosAttributes& previous, const Write& also, std::function<void()> done);
    void reload();
    void refresh();
    void report(std::uint32_t kind, EOS_ProductUserId member = nullptr) {
        report(kind, member, Refusal{});
    }

    void report(std::uint32_t kind, EOS_ProductUserId member, const Refusal& refusal);
    void checkOwner();
    [[nodiscard]] std::optional<Refusal> findRefusal(EOS_HLobbyDetails found) const;
    [[nodiscard]] Refusal describe(EOS_EResult result) const;
    [[nodiscard]] EosAttributes loadMember(EOS_ProductUserId member) const;
    [[nodiscard]] HaylenResult checkOwnership(std::string_view denied, HaylenError* error) const;
    [[nodiscard]] EOS_ProductUserId findMember(std::string_view member) const;
    [[nodiscard]] EOS_ProductUserId getOwner() const;
    [[nodiscard]] std::string getName(EOS_ProductUserId member) const;
    [[nodiscard]] bool isThis(const char* lobby) const {
        return entered && lobby != nullptr && id == lobby;
    }

    static void EOS_CALL onLobbyUpdated(const EOS_Lobby_LobbyUpdateReceivedCallbackInfo* info);
    static void EOS_CALL onMemberUpdated(const EOS_Lobby_LobbyMemberUpdateReceivedCallbackInfo* info);
    static void EOS_CALL onMemberStatus(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo* info);

    static HaylenResult replaceData(void* self, HaylenVariant data, HaylenError* error);
    static HaylenResult replaceMemberData(void* self, HaylenVariant data, HaylenError* error);
    static HaylenResult removeMember(void* self, HaylenString member, HaylenError* error);
    static HaylenResult transferOwnership(void* self, HaylenString member, HaylenError* error);
    static HaylenResult setLocked(void* self, bool locked, HaylenError* error);
    static void release(void* self);

    EosClient& client;
    haylen::core::ContractCallback events;
    std::uint64_t group = 0;
    std::string id;
    EOS_HLobbyDetails details = nullptr;
    EOS_ProductUserId owner = nullptr;
    EosAttributes data;
    EosAttributes memberData;

    // The data of each member that the holder heard last, since the service tells of a member that joined and of its data one after the other.
    std::map<EOS_ProductUserId, EosAttributes> told;
    std::string version;
    std::optional<Hosting> hosting;
    std::vector<std::string> candidates;
    std::uint32_t maxMembers = 0;
    EOS_NotificationId lobbyUpdates = EOS_INVALID_NOTIFICATIONID;
    EOS_NotificationId memberUpdates = EOS_INVALID_NOTIFICATIONID;
    EOS_NotificationId memberStatuses = EOS_INVALID_NOTIFICATIONID;
    bool searching = false;
    bool locked = false;
    bool entered = false;
};

} // namespace epic_online_services_plugin
