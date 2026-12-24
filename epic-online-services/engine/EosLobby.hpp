#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "EosAttributes.hpp"
#include "EosClient.hpp"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractCallback.hpp"

namespace epic_online_services_plugin {

// A lobby of Epic Online Services that the user hosts or joins, which tells its holder through its events when the user entered it, when members join and leave, when its data or its owner changes and when the service closes it. Each member writes its name into an attribute of its own, so the events name the members that the services show only by id. The engine holds the lobby until it lets it go, and then the user leaves it.
class EosLobby final {
  public:
    static const HaylenNetLobbyTable kTable;

    // The bucket that every lobby of the plugin lives in, which searches name, so the lobbies of other tools of the same product stay apart.
    static constexpr const char* kBucket = "haylen";

    // The member attribute that holds the name of each member.
    static constexpr const char* kNameKey = "haylen.name";

    EosLobby(EosClient& value, haylen::core::ContractCallback callback);
    EosLobby(const EosLobby&) = delete;
    EosLobby& operator=(const EosLobby&) = delete;

    void host(EOS_ELobbyPermissionLevel permission, std::uint32_t maxMembers, EosAttributes values);
    void join(const std::string& lobby);

  private:
    void enter();
    void listen();
    void forget();
    void update(const EosAttributes* previous, std::function<void()> done);
    void reload();
    void report(std::uint32_t kind, EOS_ProductUserId member = nullptr, const std::string& message = {});
    void checkOwner();
    [[nodiscard]] EOS_ProductUserId getOwner() const;
    [[nodiscard]] std::string getName(EOS_ProductUserId member) const;
    [[nodiscard]] bool isThis(const char* lobby) const {
        return entered && lobby != nullptr && id == lobby;
    }

    static void EOS_CALL onLobbyUpdated(const EOS_Lobby_LobbyUpdateReceivedCallbackInfo* info);
    static void EOS_CALL onMemberStatus(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo* info);

    static HaylenResult setData(void* self, HaylenVariant data, HaylenError* error);
    static void release(void* self);

    EosClient& client;
    haylen::core::ContractCallback events;
    std::uint64_t group = 0;
    std::string id;
    EOS_HLobbyDetails details = nullptr;
    EOS_ProductUserId owner = nullptr;
    EosAttributes data;
    std::uint32_t maxMembers = 0;
    EOS_NotificationId lobbyUpdates = EOS_INVALID_NOTIFICATIONID;
    EOS_NotificationId memberStatuses = EOS_INVALID_NOTIFICATIONID;
    bool entered = false;
};

} // namespace epic_online_services_plugin
