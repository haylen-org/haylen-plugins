#include "EosLobby.hpp"

#include <functional>
#include <optional>
#include <utility>

#include "Contract.hpp"

namespace epic_online_services_plugin {

const HaylenNetLobbyTable EosLobby::kTable{&EosLobby::setData, &EosLobby::release};

EosLobby::EosLobby(EosClient& value, haylen::core::ContractCallback callback) : client(value), events(std::move(callback)), group(value.createGroup()) {}

// The owner of a new lobby writes its data and its own name before the holder hears that it entered.
void EosLobby::host(EOS_ELobbyPermissionLevel permission, std::uint32_t members, EosAttributes values) {
    data = std::move(values);
    EOS_Lobby_CreateLobbyOptions options{};
    options.ApiVersion = EOS_LOBBY_CREATELOBBY_API_LATEST;
    options.LocalUserId = client.getUser().product;
    options.MaxLobbyMembers = members;
    options.PermissionLevel = permission;
    options.bPresenceEnabled = permission == EOS_ELobbyPermissionLevel::EOS_LPL_INVITEONLY ? EOS_FALSE : EOS_TRUE;
    options.bAllowInvites = EOS_TRUE;
    options.BucketId = kBucket;
    options.bDisableHostMigration = EOS_FALSE;
    options.bEnableRTCRoom = EOS_FALSE;
    options.bEnableJoinById = EOS_TRUE;
    // clang-format off
    void* waiting = client.await<EOS_Lobby_CreateLobbyCallbackInfo>(group, [this](const void* result) {
        const auto& created = *static_cast<const EOS_Lobby_CreateLobbyCallbackInfo*>(result);
        if (created.ResultCode != EOS_EResult::EOS_Success || created.LobbyId == nullptr) {
            report(HAYLEN_NET_LOBBY_EVENT_KIND_FAILED, nullptr, "Epic Online Services did not create the lobby: " + client.describe(created.ResultCode) + ".");
            return;
        }

        id = created.LobbyId;
        const EosAttributes none;
        update(&none, [this]() { enter(); });
    });
    // clang-format on
    client.getApi().lobbyCreateLobby(client.getInterfaces().lobby, &options, waiting, &EosClient::complete<EOS_Lobby_CreateLobbyCallbackInfo>);
}

void EosLobby::join(const std::string& lobby) {
    EOS_Lobby_JoinLobbyByIdOptions options{};
    options.ApiVersion = EOS_LOBBY_JOINLOBBYBYID_API_LATEST;
    options.LobbyId = lobby.c_str();
    options.LocalUserId = client.getUser().product;
    options.bPresenceEnabled = EOS_TRUE;
    // clang-format off
    void* waiting = client.await<EOS_Lobby_JoinLobbyByIdCallbackInfo>(group, [this, lobby](const void* result) {
        const auto& joined = *static_cast<const EOS_Lobby_JoinLobbyByIdCallbackInfo*>(result);
        if (joined.ResultCode != EOS_EResult::EOS_Success) {
            report(HAYLEN_NET_LOBBY_EVENT_KIND_FAILED, nullptr, "The lobby is full, closed or no longer there: " + client.describe(joined.ResultCode) + ".");
            return;
        }

        id = lobby;
        update(nullptr, nullptr);
        enter();
    });
    // clang-format on
    client.getApi().lobbyJoinLobbyById(client.getInterfaces().lobby, &options, waiting, &EosClient::complete<EOS_Lobby_JoinLobbyByIdCallbackInfo>);
}

// The holder hears that the user entered, then the owner, then every member with the user among them.
void EosLobby::enter() {
    entered = true;
    listen();
    reload();
    report(HAYLEN_NET_LOBBY_EVENT_KIND_ENTERED);
    owner = getOwner();
    report(HAYLEN_NET_LOBBY_EVENT_KIND_OWNER_CHANGED, owner);
    if (details == nullptr) {
        return;
    }

    EOS_LobbyDetails_GetMemberCountOptions countOptions{};
    countOptions.ApiVersion = EOS_LOBBYDETAILS_GETMEMBERCOUNT_API_LATEST;
    const std::uint32_t count = client.getApi().lobbyDetailsGetMemberCount(details, &countOptions);
    for (std::uint32_t index = 0; index < count; ++index) {
        EOS_LobbyDetails_GetMemberByIndexOptions memberOptions{};
        memberOptions.ApiVersion = EOS_LOBBYDETAILS_GETMEMBERBYINDEX_API_LATEST;
        memberOptions.MemberIndex = index;
        report(HAYLEN_NET_LOBBY_EVENT_KIND_JOINED, client.getApi().lobbyDetailsGetMemberByIndex(details, &memberOptions));
    }
}

void EosLobby::listen() {
    const EosApi& api = client.getApi();
    EOS_Lobby_AddNotifyLobbyUpdateReceivedOptions updateOptions{};
    updateOptions.ApiVersion = EOS_LOBBY_ADDNOTIFYLOBBYUPDATERECEIVED_API_LATEST;
    lobbyUpdates = api.lobbyAddNotifyLobbyUpdateReceived(client.getInterfaces().lobby, &updateOptions, this, &EosLobby::onLobbyUpdated);
    EOS_Lobby_AddNotifyLobbyMemberStatusReceivedOptions statusOptions{};
    statusOptions.ApiVersion = EOS_LOBBY_ADDNOTIFYLOBBYMEMBERSTATUSRECEIVED_API_LATEST;
    memberStatuses = api.lobbyAddNotifyLobbyMemberStatusReceived(client.getInterfaces().lobby, &statusOptions, this, &EosLobby::onMemberStatus);
}

// The SDK removes a notification at once, so no callback reaches the lobby after this.
void EosLobby::forget() {
    client.forget(group);
    if (!client.isRunning()) {
        return;
    }

    if (lobbyUpdates != EOS_INVALID_NOTIFICATIONID) {
        client.getApi().lobbyRemoveNotifyLobbyUpdateReceived(client.getInterfaces().lobby, std::exchange(lobbyUpdates, EOS_INVALID_NOTIFICATIONID));
    }
    if (memberStatuses != EOS_INVALID_NOTIFICATIONID) {
        client.getApi().lobbyRemoveNotifyLobbyMemberStatusReceived(client.getInterfaces().lobby, std::exchange(memberStatuses, EOS_INVALID_NOTIFICATIONID));
    }
    if (details != nullptr) {
        client.getApi().lobbyDetailsRelease(std::exchange(details, nullptr));
    }
}

// Writes the name of the user into its member attribute and, for the owner, the data of the lobby in place of `previous`, and calls `done` once the service took the change or refused it.
void EosLobby::update(const EosAttributes* previous, std::function<void()> done) {
    const EosApi& api = client.getApi();
    EOS_Lobby_UpdateLobbyModificationOptions modificationOptions{};
    modificationOptions.ApiVersion = EOS_LOBBY_UPDATELOBBYMODIFICATION_API_LATEST;
    modificationOptions.LocalUserId = client.getUser().product;
    modificationOptions.LobbyId = id.c_str();
    EOS_HLobbyModification modification = nullptr;
    if (api.lobbyUpdateLobbyModification(client.getInterfaces().lobby, &modificationOptions, &modification) != EOS_EResult::EOS_Success) {
        if (done) {
            done();
        }
        return;
    }

    if (previous != nullptr) {
        data.write(api, modification, *previous);
    }
    const std::string key = kNameKey;
    const EosAttributes::Value value = client.getUser().name;
    const EOS_Lobby_AttributeData name = EosAttributes::describe(key, value);
    EOS_LobbyModification_AddMemberAttributeOptions memberOptions{};
    memberOptions.ApiVersion = EOS_LOBBYMODIFICATION_ADDMEMBERATTRIBUTE_API_LATEST;
    memberOptions.Attribute = &name;
    memberOptions.Visibility = EOS_ELobbyAttributeVisibility::EOS_LAT_PUBLIC;
    api.lobbyModificationAddMemberAttribute(modification, &memberOptions);

    EOS_Lobby_UpdateLobbyOptions updateOptions{};
    updateOptions.ApiVersion = EOS_LOBBY_UPDATELOBBY_API_LATEST;
    updateOptions.LobbyModificationHandle = modification;
    // clang-format off
    void* waiting = client.await<EOS_Lobby_UpdateLobbyCallbackInfo>(group, [done = std::move(done)](const void*) {
        if (done) {
            done();
        }
    });
    // clang-format on
    api.lobbyUpdateLobby(client.getInterfaces().lobby, &updateOptions, waiting, &EosClient::complete<EOS_Lobby_UpdateLobbyCallbackInfo>);
    api.lobbyModificationRelease(modification);
}

void EosLobby::reload() {
    if (details != nullptr) {
        client.getApi().lobbyDetailsRelease(std::exchange(details, nullptr));
    }

    EOS_Lobby_CopyLobbyDetailsHandleOptions options{};
    options.ApiVersion = EOS_LOBBY_COPYLOBBYDETAILSHANDLE_API_LATEST;
    options.LobbyId = id.c_str();
    options.LocalUserId = client.getUser().product;
    if (client.getApi().lobbyCopyLobbyDetailsHandle(client.getInterfaces().lobby, &options, &details) != EOS_EResult::EOS_Success) {
        details = nullptr;
        return;
    }

    EOS_LobbyDetails_CopyInfoOptions infoOptions{};
    infoOptions.ApiVersion = EOS_LOBBYDETAILS_COPYINFO_API_LATEST;
    EOS_LobbyDetails_Info* info = nullptr;
    if (client.getApi().lobbyDetailsCopyInfo(details, &infoOptions, &info) == EOS_EResult::EOS_Success && info != nullptr) {
        maxMembers = info->MaxMembers;
        client.getApi().lobbyDetailsInfoRelease(info);
    }
    data = EosAttributes::load(client.getApi(), details);
}

void EosLobby::report(std::uint32_t kind, EOS_ProductUserId member, const std::string& message) {
    const std::string memberId = client.toText(member);
    const std::string name = getName(member);
    HaylenNetLobbyEvent event{};
    event.header.type = HAYLEN_NET_LOBBY_EVENT_TYPE;
    event.kind = kind;
    event.lobby = Contract::text(id);
    event.member = Contract::text(memberId);
    event.name = Contract::text(name);
    event.maxMembers = maxMembers;
    event.data = data.view();
    event.message = Contract::text(message);
    client.protect("A listener of a lobby", [&]() { events.invoke(event.header); });
}

void EosLobby::checkOwner() {
    const EOS_ProductUserId current = getOwner();
    if (current != owner) {
        owner = current;
        report(HAYLEN_NET_LOBBY_EVENT_KIND_OWNER_CHANGED, owner);
    }
}

EOS_ProductUserId EosLobby::getOwner() const {
    if (details == nullptr) {
        return nullptr;
    }

    EOS_LobbyDetails_GetLobbyOwnerOptions options{};
    options.ApiVersion = EOS_LOBBYDETAILS_GETLOBBYOWNER_API_LATEST;
    return client.getApi().lobbyDetailsGetLobbyOwner(details, &options);
}

// A member that has not written its name yet, such as one that joined a moment ago, has an empty name.
std::string EosLobby::getName(EOS_ProductUserId member) const {
    if (member == nullptr || details == nullptr) {
        return {};
    }

    EOS_LobbyDetails_CopyMemberAttributeByKeyOptions options{};
    options.ApiVersion = EOS_LOBBYDETAILS_COPYMEMBERATTRIBUTEBYKEY_API_LATEST;
    options.TargetUserId = member;
    options.AttrKey = kNameKey;
    EOS_Lobby_Attribute* attribute = nullptr;
    if (client.getApi().lobbyDetailsCopyMemberAttributeByKey(details, &options, &attribute) != EOS_EResult::EOS_Success || attribute == nullptr) {
        return {};
    }

    std::string name;
    if (attribute->Data != nullptr && attribute->Data->ValueType == EOS_EAttributeType::EOS_AT_STRING && attribute->Data->Value.AsUtf8 != nullptr) {
        name = attribute->Data->Value.AsUtf8;
    }
    client.getApi().lobbyAttributeRelease(attribute);
    return name;
}

void EOS_CALL EosLobby::onLobbyUpdated(const EOS_Lobby_LobbyUpdateReceivedCallbackInfo* info) {
    auto* lobby = static_cast<EosLobby*>(info->ClientData);
    // clang-format off
    lobby->client.protect("The update of a lobby", [&]() {
        if (!lobby->isThis(info->LobbyId)) {
            return;
        }

        const EosAttributes previous = lobby->data;
        lobby->reload();
        if (!lobby->data.isSame(previous)) {
            lobby->report(HAYLEN_NET_LOBBY_EVENT_KIND_DATA_CHANGED);
        }
        lobby->checkOwner();
    });
    // clang-format on
}

// A kick of the user or the end of the lobby closes it for the holder, and every other change of a member reaches it as a join, a leave or a new owner.
void EOS_CALL EosLobby::onMemberStatus(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo* info) {
    auto* lobby = static_cast<EosLobby*>(info->ClientData);
    // clang-format off
    lobby->client.protect("The change of a member of a lobby", [&]() {
        if (!lobby->isThis(info->LobbyId)) {
            return;
        }

        lobby->reload();
        const bool local = info->TargetUserId == lobby->client.getUser().product;
        switch (info->CurrentStatus) {
        case EOS_ELobbyMemberStatus::EOS_LMS_JOINED:
            lobby->report(HAYLEN_NET_LOBBY_EVENT_KIND_JOINED, info->TargetUserId);
            break;
        case EOS_ELobbyMemberStatus::EOS_LMS_CLOSED:
            lobby->entered = false;
            lobby->report(HAYLEN_NET_LOBBY_EVENT_KIND_CLOSED, nullptr, "The owner closed the lobby.");
            break;
        case EOS_ELobbyMemberStatus::EOS_LMS_KICKED:
            if (local) {
                lobby->entered = false;
                lobby->report(HAYLEN_NET_LOBBY_EVENT_KIND_CLOSED, nullptr, "The owner removed the user from the lobby.");
                break;
            }
            lobby->report(HAYLEN_NET_LOBBY_EVENT_KIND_LEFT, info->TargetUserId);
            break;
        case EOS_ELobbyMemberStatus::EOS_LMS_PROMOTED:
            break;
        default:
            lobby->report(HAYLEN_NET_LOBBY_EVENT_KIND_LEFT, info->TargetUserId);
            break;
        }
        lobby->checkOwner();
    });
    // clang-format on
}

HaylenResult EosLobby::setData(void* self, HaylenVariant values, HaylenError* error) {
    auto* lobby = static_cast<EosLobby*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        std::optional<EosAttributes> read = EosAttributes::read(values);
        if (!read) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The data of a lobby of Epic Online Services is a table of texts, numbers and booleans.");
        }
        if (!lobby->entered || lobby->owner != lobby->client.getUser().product) {
            return Contract::fail(error, HAYLEN_RESULT_DENIED, "Only the owner of a lobby of Epic Online Services changes its data.");
        }

        const EosAttributes previous = std::exchange(lobby->data, std::move(*read));
        lobby->update(&previous, nullptr);
        return HAYLEN_RESULT_OK;
    });
}

// The user leaves the lobby as the engine lets it go, and the leave completes on its own after the lobby is gone.
void EosLobby::release(void* self) {
    auto* lobby = static_cast<EosLobby*>(self);
    lobby->forget();
    if (lobby->entered && lobby->client.isRunning()) {
        EOS_Lobby_LeaveLobbyOptions options{};
        options.ApiVersion = EOS_LOBBY_LEAVELOBBY_API_LATEST;
        options.LocalUserId = lobby->client.getUser().product;
        options.LobbyId = lobby->id.c_str();
        void* waiting = lobby->client.await<EOS_Lobby_LeaveLobbyCallbackInfo>(0, nullptr);
        lobby->client.getApi().lobbyLeaveLobby(lobby->client.getInterfaces().lobby, &options, waiting, &EosClient::complete<EOS_Lobby_LeaveLobbyCallbackInfo>);
    }

    delete lobby;
}

} // namespace epic_online_services_plugin
