#include "SteamLobby.hpp"

#include <optional>
#include <utility>

#include "Contract.hpp"

namespace steam_plugin {

const HaylenNetLobbyTable SteamLobby::kTable{&SteamLobby::replaceData, &SteamLobby::replaceMemberData, &SteamLobby::removeMember, &SteamLobby::transferOwnership, &SteamLobby::setLocked, &SteamLobby::release};

SteamLobby::SteamLobby(SteamClient& value, haylen::core::ContractCallback callback) : client(value), events(std::move(callback)), group(value.createGroup()) {}

void SteamLobby::host(Hosting options) {
    version = options.version;
    memberData = options.memberData;
    hosting = std::move(options);
    create();
}

// The owner of a new lobby writes its data and its version before anyone finds it.
void SteamLobby::create() {
    // clang-format off
    client.await(group, client.getInterfaces().matchmaking->CreateLobby(hosting->type, hosting->maxMembers), LobbyCreated_t::k_iCallback, [this](const void* result, bool failed) {
        const auto* created = static_cast<const LobbyCreated_t*>(result);
        if (failed || created->m_eResult != k_EResultOK) {
            report(HAYLEN_NET_LOBBY_EVENT_KIND_FAILED, CSteamID(), {.message = "Steam did not create the lobby. Check the connection of Steam and try again."});
            return;
        }

        ISteamMatchmaking* matchmaking = client.getInterfaces().matchmaking;
        id = CSteamID(created->m_ulSteamIDLobby);
        data = std::move(hosting->data);
        data.write(*matchmaking, id, {});
        matchmaking->SetLobbyData(id, LobbyData::kVersionKey, version.c_str());
        enter();
    });
    // clang-format on
}

void SteamLobby::join(CSteamID lobby, LobbyData memberValues, std::string appVersion) {
    memberData = std::move(memberValues);
    version = std::move(appVersion);
    check(lobby);
}

// Steam lists only the lobbies that others may join, and one that filled up or closed meanwhile gives way to the next.
void SteamLobby::joinOrHost(const LobbyData& filter, Hosting options) {
    version = options.version;
    memberData = options.memberData;
    hosting = std::move(options);
    searching = true;
    ISteamMatchmaking* matchmaking = client.getInterfaces().matchmaking;
    filter.filter(*matchmaking);
    matchmaking->AddRequestLobbyListStringFilter(LobbyData::kVersionKey, version.c_str(), k_ELobbyComparisonEqual);
    matchmaking->AddRequestLobbyListFilterSlotsAvailable(1);
    // clang-format off
    client.await(group, matchmaking->RequestLobbyList(), LobbyMatchList_t::k_iCallback, [this](const void* result, bool failed) {
        const std::uint32_t count = failed ? 0 : static_cast<const LobbyMatchList_t*>(result)->m_nLobbiesMatching;
        for (std::uint32_t index = count; index > 0; --index) {
            candidates.push_back(client.getInterfaces().matchmaking->GetLobbyByIndex(static_cast<int>(index - 1)));
        }

        tryNext();
    });
    // clang-format on
}

void SteamLobby::tryNext() {
    if (candidates.empty()) {
        searching = false;
        create();
        return;
    }

    const CSteamID lobby = candidates.back();
    candidates.pop_back();
    check(lobby);
}

// The version and the lock of a lobby are part of its data, which Steam sends before the user joins, so nobody inside sees a player come and go who may not stay.
void SteamLobby::check(CSteamID lobby) {
    asked = lobby;
    // clang-format off
    if (!checking) {
        checking = true;
        client.listen(group, LobbyDataUpdate_t::k_iCallback, [this](const void* result) {
            const auto& update = *static_cast<const LobbyDataUpdate_t*>(result);
            if (entered || !asked.IsValid() || update.m_ulSteamIDLobby != asked.ConvertToUint64() || update.m_ulSteamIDMember != update.m_ulSteamIDLobby) {
                return;
            }

            const CSteamID known = std::exchange(asked, CSteamID());
            if (update.m_bSuccess == 0) {
                refuse({.code = HAYLEN_NET_FAILURE_CODE_NOT_FOUND, .message = "The lobby is no longer there."});
            } else {
                ask(known);
            }
        });
    }
    // clang-format on

    if (!client.getInterfaces().matchmaking->RequestLobbyData(lobby)) {
        asked = CSteamID();
        refuse({.message = "Steam did not read the lobby. Check the connection of Steam and try again."});
    }
}

void SteamLobby::ask(CSteamID lobby) {
    ISteamMatchmaking* matchmaking = client.getInterfaces().matchmaking;
    if (version != matchmaking->GetLobbyData(lobby, LobbyData::kVersionKey)) {
        refuse({.code = HAYLEN_NET_FAILURE_CODE_VERSION_MISMATCH, .message = "The players of the lobby have another version of the app. Update the app on every device."});
        return;
    }
    if (isLocked(lobby)) {
        refuse({.code = HAYLEN_NET_FAILURE_CODE_LOBBY_LOCKED, .message = "The owner of the lobby locked it."});
        return;
    }

    // clang-format off
    client.await(group, matchmaking->JoinLobby(lobby), LobbyEnter_t::k_iCallback, [this, lobby](const void* result, bool failed) {
        const std::uint32_t response = failed ? k_EChatRoomEnterResponseError : static_cast<const LobbyEnter_t*>(result)->m_EChatRoomEnterResponse;
        if (response != k_EChatRoomEnterResponseSuccess) {
            refuse(describe(response));
            return;
        }

        id = lobby;
        searching = false;
        data = LobbyData::load(*client.getInterfaces().matchmaking, id);
        enter();
    });
    // clang-format on
}

// A search goes on with the next lobby, and a join tells its holder why it failed.
void SteamLobby::refuse(Refusal refusal) {
    if (searching) {
        tryNext();
        return;
    }

    report(HAYLEN_NET_LOBBY_EVENT_KIND_FAILED, CSteamID(), refusal);
}

SteamLobby::Refusal SteamLobby::describe(std::uint32_t response) {
    switch (response) {
    case k_EChatRoomEnterResponseDoesntExist:
        return {.code = HAYLEN_NET_FAILURE_CODE_NOT_FOUND, .message = "The lobby is no longer there."};
    case k_EChatRoomEnterResponseFull:
        return {.code = HAYLEN_NET_FAILURE_CODE_LOBBY_FULL, .message = "The lobby is full."};
    default:
        return {.message = "Steam did not let the user into the lobby."};
    }
}

// The holder hears that the user entered, then the owner, then every member with the user among them.
void SteamLobby::enter() {
    ISteamMatchmaking* matchmaking = client.getInterfaces().matchmaking;
    entered = true;
    locked = isLocked(id);
    matchmaking->SetLobbyMemberData(id, LobbyData::kMemberKey, memberData.toText().c_str());
    listen();
    report(HAYLEN_NET_LOBBY_EVENT_KIND_ENTERED, getUser());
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
        if (!isThis(update.m_ulSteamIDLobby) || update.m_bSuccess == 0) {
            return;
        }

        if (update.m_ulSteamIDMember != update.m_ulSteamIDLobby) {
            const CSteamID member(update.m_ulSteamIDMember);
            const auto known = told.find(update.m_ulSteamIDMember);
            if (known == told.end() || !known->second.isSame(loadMember(member))) {
                report(HAYLEN_NET_LOBBY_EVENT_KIND_MEMBER_DATA_CHANGED, member);
            }
            return;
        }

        LobbyData current = LobbyData::load(*client.getInterfaces().matchmaking, id);
        if (!current.isSame(data)) {
            data = std::move(current);
            report(HAYLEN_NET_LOBBY_EVENT_KIND_DATA_CHANGED);
        }

        const bool closed = isLocked(id);
        if (closed != locked) {
            locked = closed;
            report(HAYLEN_NET_LOBBY_EVENT_KIND_LOCK_CHANGED);
        }

        checkOwner();
    });
    client.listen(group, LobbyKicked_t::k_iCallback, [this](const void* result) {
        const auto& kicked = *static_cast<const LobbyKicked_t*>(result);
        if (isThis(kicked.m_ulSteamIDLobby)) {
            entered = false;
            report(HAYLEN_NET_LOBBY_EVENT_KIND_CLOSED, CSteamID(), {.message = "Steam closed the lobby."});
        }
    });
    // clang-format on
}

void SteamLobby::report(std::uint32_t kind, CSteamID member, const Refusal& refusal) {
    const std::string lobby = id.IsValid() ? std::to_string(id.ConvertToUint64()) : std::string();
    const std::string memberId = member.IsValid() ? std::to_string(member.ConvertToUint64()) : std::string();
    const std::string name = member.IsValid() ? client.getInterfaces().friends->GetFriendPersonaName(member) : "";
    LobbyData values = member.IsValid() ? loadMember(member) : LobbyData();
    HaylenNetLobbyEvent event{};
    event.header.type = HAYLEN_NET_LOBBY_EVENT_TYPE;
    event.kind = kind;
    event.lobby = Contract::text(lobby);
    event.member = Contract::text(memberId);
    event.name = Contract::text(name);
    event.maxMembers = id.IsValid() ? static_cast<std::uint32_t>(client.getInterfaces().matchmaking->GetLobbyMemberLimit(id)) : 0;
    event.data = data.view();
    event.code = refusal.code;
    event.message = Contract::text(refusal.message);
    event.memberData = values.view();
    if (kind == HAYLEN_NET_LOBBY_EVENT_KIND_JOINED || kind == HAYLEN_NET_LOBBY_EVENT_KIND_MEMBER_DATA_CHANGED) {
        told.insert_or_assign(member.ConvertToUint64(), values);
    }
    event.locked = locked;
    client.protect("A listener of a lobby", [&]() { events.invoke(event.header); });
}

void SteamLobby::checkOwner() {
    const CSteamID current = client.getInterfaces().matchmaking->GetLobbyOwner(id);
    if (current != owner) {
        owner = current;
        report(HAYLEN_NET_LOBBY_EVENT_KIND_OWNER_CHANGED, owner);
    }
}

CSteamID SteamLobby::getUser() const {
    return client.getInterfaces().user->GetSteamID();
}

// The values of the user itself are known at once, while those of the others arrive from Steam.
LobbyData SteamLobby::loadMember(CSteamID member) const {
    if (member == getUser()) {
        return memberData;
    }

    const char* text = client.getInterfaces().matchmaking->GetLobbyMemberData(id, member, LobbyData::kMemberKey);
    return LobbyData::fromText(text != nullptr ? text : "");
}

bool SteamLobby::isLocked(CSteamID lobby) const {
    return std::string_view(client.getInterfaces().matchmaking->GetLobbyData(lobby, LobbyData::kLockedKey)) == "true";
}

HaylenResult SteamLobby::checkOwnership(std::string_view denied, HaylenError* error) const {
    if (!entered) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, "The user is not in the lobby, since it still joins or since the lobby ended.");
    }
    if (owner != getUser()) {
        return Contract::fail(error, HAYLEN_RESULT_DENIED, denied);
    }

    return HAYLEN_RESULT_OK;
}

std::optional<CSteamID> SteamLobby::findMember(std::string_view member) const {
    ISteamMatchmaking* matchmaking = client.getInterfaces().matchmaking;
    const int count = matchmaking->GetNumLobbyMembers(id);
    for (int index = 0; index < count; ++index) {
        const CSteamID found = matchmaking->GetLobbyMemberByIndex(id, index);
        if (std::to_string(found.ConvertToUint64()) == member) {
            return found;
        }
    }

    return std::nullopt;
}

HaylenResult SteamLobby::replaceData(void* self, HaylenVariant values, HaylenError* error) {
    auto* lobby = static_cast<SteamLobby*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        std::optional<LobbyData> read = LobbyData::read(values);
        if (!read) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The data of a Steam lobby is a table of texts, numbers and booleans.");
        }

        const HaylenResult checked = lobby->checkOwnership("Only the owner of a Steam lobby changes its data.", error);
        if (checked == HAYLEN_RESULT_OK) {
            read->write(*lobby->client.getInterfaces().matchmaking, lobby->id, lobby->data);
        }

        return checked;
    });
}

HaylenResult SteamLobby::replaceMemberData(void* self, HaylenVariant values, HaylenError* error) {
    auto* lobby = static_cast<SteamLobby*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        std::optional<LobbyData> read = LobbyData::read(values);
        if (!read) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The data of a member of a Steam lobby is a table of texts, numbers and booleans.");
        }
        if (!lobby->entered) {
            return Contract::fail(error, HAYLEN_RESULT_FAILED, "The user is not in the lobby, since it still joins or since the lobby ended.");
        }

        lobby->memberData = std::move(*read);
        lobby->client.getInterfaces().matchmaking->SetLobbyMemberData(lobby->id, LobbyData::kMemberKey, lobby->memberData.toText().c_str());
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult SteamLobby::removeMember(void*, HaylenString, HaylenError* error) {
    return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "Steam takes no member out of a lobby. Lock the lobby and end the match without the player instead.");
}

HaylenResult SteamLobby::transferOwnership(void* self, HaylenString member, HaylenError* error) {
    auto* lobby = static_cast<SteamLobby*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        const HaylenResult checked = lobby->checkOwnership("Only the owner of a Steam lobby hands it to another member.", error);
        if (checked != HAYLEN_RESULT_OK) {
            return checked;
        }

        const std::optional<CSteamID> next = lobby->findMember(Contract::view(member));
        if (!next || !lobby->client.getInterfaces().matchmaking->SetLobbyOwner(lobby->id, *next)) {
            return Contract::fail(error, HAYLEN_RESULT_FAILED, "The lobby has no member with the id \"" + std::string(Contract::view(member)) + "\".");
        }

        lobby->checkOwner();
        return HAYLEN_RESULT_OK;
    });
}

// Steam keeps everyone out of a lobby that nobody may join, and its data tells the members and whoever holds its id.
HaylenResult SteamLobby::setLocked(void* self, bool value, HaylenError* error) {
    auto* lobby = static_cast<SteamLobby*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        const HaylenResult checked = lobby->checkOwnership("Only the owner of a Steam lobby locks it.", error);
        if (checked != HAYLEN_RESULT_OK) {
            return checked;
        }

        ISteamMatchmaking* matchmaking = lobby->client.getInterfaces().matchmaking;
        matchmaking->SetLobbyJoinable(lobby->id, !value);
        matchmaking->SetLobbyData(lobby->id, LobbyData::kLockedKey, value ? "true" : "false");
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
