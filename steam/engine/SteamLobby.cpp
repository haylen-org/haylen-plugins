#include "SteamLobby.hpp"

#include <optional>
#include <utility>

#include "Contract.hpp"

namespace steam_plugin {

const HaylenNetLobbyTable SteamLobby::kTable{&SteamLobby::setData, &SteamLobby::release};

SteamLobby::SteamLobby(SteamClient& value, haylen::core::ContractCallback callback) : client(value), events(std::move(callback)), group(value.createGroup()) {}

// The owner of a new lobby writes its data before anyone finds it.
void SteamLobby::host(ELobbyType type, int maxMembers, LobbyData values) {
    data = std::move(values);
    // clang-format off
    client.await(group, client.getInterfaces().matchmaking->CreateLobby(type, maxMembers), LobbyCreated_t::k_iCallback, [this](const void* result, bool failed) {
        const auto* created = static_cast<const LobbyCreated_t*>(result);
        if (failed || created->m_eResult != k_EResultOK) {
            report(HAYLEN_NET_LOBBY_EVENT_KIND_FAILED, CSteamID(), "Steam did not create the lobby. Check the connection of Steam and try again.");
            return;
        }

        id = CSteamID(created->m_ulSteamIDLobby);
        data.write(*client.getInterfaces().matchmaking, id);
        enter();
    });
    // clang-format on
}

void SteamLobby::join(CSteamID lobby) {
    // clang-format off
    client.await(group, client.getInterfaces().matchmaking->JoinLobby(lobby), LobbyEnter_t::k_iCallback, [this, lobby](const void* result, bool failed) {
        const auto* joined = static_cast<const LobbyEnter_t*>(result);
        if (failed || joined->m_EChatRoomEnterResponse != k_EChatRoomEnterResponseSuccess) {
            report(HAYLEN_NET_LOBBY_EVENT_KIND_FAILED, CSteamID(), "The lobby is full, closed or no longer there.");
            return;
        }

        id = lobby;
        data = LobbyData::load(*client.getInterfaces().matchmaking, id);
        enter();
    });
    // clang-format on
}

// The holder hears that the user entered, then the owner, then every member with the user among them.
void SteamLobby::enter() {
    ISteamMatchmaking* matchmaking = client.getInterfaces().matchmaking;
    entered = true;
    listen();
    report(HAYLEN_NET_LOBBY_EVENT_KIND_ENTERED);
    owner = matchmaking->GetLobbyOwner(id);
    report(HAYLEN_NET_LOBBY_EVENT_KIND_OWNER_CHANGED, owner);
    const int count = matchmaking->GetNumLobbyMembers(id);
    for (int index = 0; index < count; ++index) {
        report(HAYLEN_NET_LOBBY_EVENT_KIND_JOINED, matchmaking->GetLobbyMemberByIndex(id, index));
    }
}

void SteamLobby::listen() {
    // clang-format off
    client.listen(group, LobbyChatUpdate_t::k_iCallback, [this](const void* result) {
        const auto& update = *static_cast<const LobbyChatUpdate_t*>(result);
        if (!isThis(update.m_ulSteamIDLobby)) {
            return;
        }

        const bool joined = (update.m_rgfChatMemberStateChange & k_EChatMemberStateChangeEntered) != 0;
        report(joined ? HAYLEN_NET_LOBBY_EVENT_KIND_JOINED : HAYLEN_NET_LOBBY_EVENT_KIND_LEFT, CSteamID(update.m_ulSteamIDUserChanged));
        checkOwner();
    });
    client.listen(group, LobbyDataUpdate_t::k_iCallback, [this](const void* result) {
        const auto& update = *static_cast<const LobbyDataUpdate_t*>(result);
        if (!isThis(update.m_ulSteamIDLobby) || update.m_ulSteamIDMember != update.m_ulSteamIDLobby || update.m_bSuccess == 0) {
            return;
        }

        data = LobbyData::load(*client.getInterfaces().matchmaking, id);
        report(HAYLEN_NET_LOBBY_EVENT_KIND_DATA_CHANGED);
        checkOwner();
    });
    client.listen(group, LobbyKicked_t::k_iCallback, [this](const void* result) {
        const auto& kicked = *static_cast<const LobbyKicked_t*>(result);
        if (isThis(kicked.m_ulSteamIDLobby)) {
            entered = false;
            report(HAYLEN_NET_LOBBY_EVENT_KIND_CLOSED, CSteamID(), "Steam closed the lobby.");
        }
    });
    // clang-format on
}

void SteamLobby::report(std::uint32_t kind, CSteamID member, const std::string& message) {
    const std::string lobby = id.IsValid() ? std::to_string(id.ConvertToUint64()) : std::string();
    const std::string memberId = member.IsValid() ? std::to_string(member.ConvertToUint64()) : std::string();
    const std::string name = member.IsValid() ? client.getInterfaces().friends->GetFriendPersonaName(member) : "";
    HaylenNetLobbyEvent event{};
    event.header.type = HAYLEN_NET_LOBBY_EVENT_TYPE;
    event.kind = kind;
    event.lobby = Contract::text(lobby);
    event.member = Contract::text(memberId);
    event.name = Contract::text(name);
    event.maxMembers = id.IsValid() ? static_cast<std::uint32_t>(client.getInterfaces().matchmaking->GetLobbyMemberLimit(id)) : 0;
    event.data = data.view();
    event.message = Contract::text(message);
    client.protect("A listener of a lobby", [&]() { events.invoke(event.header); });
}

void SteamLobby::checkOwner() {
    const CSteamID current = client.getInterfaces().matchmaking->GetLobbyOwner(id);
    if (current != owner) {
        owner = current;
        report(HAYLEN_NET_LOBBY_EVENT_KIND_OWNER_CHANGED, owner);
    }
}

HaylenResult SteamLobby::setData(void* self, HaylenVariant values, HaylenError* error) {
    auto* lobby = static_cast<SteamLobby*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        std::optional<LobbyData> read = LobbyData::read(values);
        if (!read) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The data of a Steam lobby is a table of texts, numbers and booleans.");
        }
        if (!lobby->entered || lobby->owner != lobby->client.getInterfaces().user->GetSteamID()) {
            return Contract::fail(error, HAYLEN_RESULT_DENIED, "Only the owner of a Steam lobby changes its data.");
        }

        lobby->data = std::move(*read);
        lobby->data.write(*lobby->client.getInterfaces().matchmaking, lobby->id);
        return HAYLEN_RESULT_OK;
    });
}

// The user leaves the lobby as the engine lets it go, and no callback of Steam reaches it after that.
void SteamLobby::release(void* self) {
    auto* lobby = static_cast<SteamLobby*>(self);
    lobby->client.forget(lobby->group);
    if (lobby->entered) {
        lobby->client.getInterfaces().matchmaking->LeaveLobby(lobby->id);
    }

    delete lobby;
}

} // namespace steam_plugin
