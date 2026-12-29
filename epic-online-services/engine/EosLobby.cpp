#include "EosLobby.hpp"

#include <cstdint>
#include <utility>
#include <variant>

#include "Contract.hpp"
#include "EosLobbySearch.hpp"

namespace epic_online_services_plugin {

const HaylenNetLobbyTable EosLobby::kTable{&EosLobby::replaceData, &EosLobby::replaceMemberData, &EosLobby::removeMember, &EosLobby::transferOwnership, &EosLobby::setLocked, &EosLobby::release};

EosLobby::EosLobby(EosClient& value, haylen::core::ContractCallback callback) : client(value), events(std::move(callback)), group(value.createGroup()) {}

void EosLobby::host(Hosting options) {
    version = options.version;
    memberData = options.memberData;
    hosting = std::move(options);
    create();
}

// The owner of a new lobby writes its data, its version and its own name before the holder hears that it entered.
void EosLobby::create() {
    EOS_Lobby_CreateLobbyOptions options{};
    options.ApiVersion = EOS_LOBBY_CREATELOBBY_API_LATEST;
    options.LocalUserId = client.getUser().product;
    options.MaxLobbyMembers = hosting->maxMembers;
    options.PermissionLevel = hosting->permission;
    options.bPresenceEnabled = hosting->permission == EOS_ELobbyPermissionLevel::EOS_LPL_INVITEONLY ? EOS_FALSE : EOS_TRUE;
    options.bAllowInvites = EOS_TRUE;
    options.BucketId = EosLobbySearch::kBucket;
    options.bDisableHostMigration = EOS_FALSE;
    options.bEnableRTCRoom = EOS_FALSE;
    options.bEnableJoinById = EOS_TRUE;
    // clang-format off
    void* waiting = client.await<EOS_Lobby_CreateLobbyCallbackInfo>(group, [this](const void* result) {
        const auto& created = *static_cast<const EOS_Lobby_CreateLobbyCallbackInfo*>(result);
        if (created.ResultCode != EOS_EResult::EOS_Success || created.LobbyId == nullptr) {
            report(HAYLEN_NET_LOBBY_EVENT_KIND_FAILED, nullptr, {.message = "Epic Online Services did not create the lobby: " + client.describe(created.ResultCode) + "."});
            return;
        }

        id = created.LobbyId;
        writeMember({}, [this](const EosApi& api, EOS_HLobbyModification modification) {
            hosting->data.write(api, modification, {});
            EosAttributes::set(api, modification, EosAttributes::kVersionKey, version);
            EosAttributes::set(api, modification, EosAttributes::kLockedKey, false);
            EosAttributes::set(api, modification, EosAttributes::kPermissionKey, static_cast<std::int64_t>(hosting->permission));
        }, [this]() { enter(); });
    });
    // clang-format on
    client.getApi().lobbyCreateLobby(client.getInterfaces().lobby, &options, waiting, &EosClient::complete<EOS_Lobby_CreateLobbyCallbackInfo>);
}

void EosLobby::join(const std::string& lobby, EosAttributes memberValues, std::string appVersion) {
    memberData = std::move(memberValues);
    version = std::move(appVersion);
    check(lobby);
}

// A lobby that filled up or closed since the search gives way to the next one.
bool EosLobby::joinOrHost(const EosAttributes& filter, Hosting options) {
    version = options.version;
    memberData = options.memberData;
    hosting = std::move(options);
    searching = true;
    const EosLobbySearch search(client, kMaxCandidates);
    if (!search.isValid()) {
        return false;
    }

    search.filter(filter, version);
    // clang-format off
    search.find(group, [this](EOS_EResult result, const EosLobbySearch& found) {
        const std::uint32_t count = result == EOS_EResult::EOS_Success ? found.getCount() : 0;
        for (std::uint32_t index = count; index > 0; --index) {
            const EosLobbySearch::Details candidate = found.getDetails(index - 1);
            if (candidate != nullptr && !findRefusal(candidate.get())) {
                EosLobbySearch::readInfo(client.getApi(), candidate.get(), [this](const EOS_LobbyDetails_Info& info) { candidates.emplace_back(info.LobbyId); });
            }
        }

        tryNext();
    });
    // clang-format on
    return true;
}

void EosLobby::tryNext() {
    if (candidates.empty()) {
        searching = false;
        create();
        return;
    }

    const std::string lobby = std::move(candidates.back());
    candidates.pop_back();
    ask(lobby);
}

// The version and the lock of a lobby are attributes that a search by its id shows before the user joins, so nobody inside sees a player come and go who may not stay. A search shows no lobby that only its id opens, which the user joins and leaves again when it may not stay.
void EosLobby::check(const std::string& lobby) {
    const EosLobbySearch search(client, 1);
    if (!search.isValid()) {
        ask(lobby);
        return;
    }

    search.setLobby(lobby);
    // clang-format off
    search.find(group, [this, lobby](EOS_EResult result, const EosLobbySearch& found) {
        const EosLobbySearch::Details known = result == EOS_EResult::EOS_Success && found.getCount() > 0 ? found.getDetails(0) : nullptr;
        const std::optional<Refusal> refusal = known != nullptr ? findRefusal(known.get()) : std::nullopt;
        if (refusal) {
            refuse(*refusal);
        } else {
            ask(lobby);
        }
    });
    // clang-format on
}

void EosLobby::ask(const std::string& lobby) {
    EOS_Lobby_JoinLobbyByIdOptions options{};
    options.ApiVersion = EOS_LOBBY_JOINLOBBYBYID_API_LATEST;
    options.LobbyId = lobby.c_str();
    options.LocalUserId = client.getUser().product;
    options.bPresenceEnabled = EOS_TRUE;
    // clang-format off
    void* waiting = client.await<EOS_Lobby_JoinLobbyByIdCallbackInfo>(group, [this, lobby](const void* result) {
        const auto& joined = *static_cast<const EOS_Lobby_JoinLobbyByIdCallbackInfo*>(result);
        if (joined.ResultCode != EOS_EResult::EOS_Success) {
            refuse(describe(joined.ResultCode));
            return;
        }

        id = lobby;
        reload();
        std::optional<Refusal> refusal = details != nullptr ? findRefusal(details) : std::nullopt;
        if (refusal && refusal->code != HAYLEN_NET_FAILURE_CODE_LOBBY_FULL) {
            leave();
            refuse(std::move(*refusal));
            return;
        }

        searching = false;
        writeMember({}, nullptr, nullptr);
        enter();
    });
    // clang-format on
    client.getApi().lobbyJoinLobbyById(client.getInterfaces().lobby, &options, waiting, &EosClient::complete<EOS_Lobby_JoinLobbyByIdCallbackInfo>);
}

// A search goes on with the next lobby, and a join tells its holder why it failed.
void EosLobby::refuse(Refusal refusal) {
    if (searching) {
        tryNext();
        return;
    }

    report(HAYLEN_NET_LOBBY_EVENT_KIND_FAILED, nullptr, refusal);
}

std::optional<EosLobby::Refusal> EosLobby::findRefusal(EOS_HLobbyDetails found) const {
    const EosApi& api = client.getApi();
    if (EosAttributes::find(api, found, EosAttributes::kVersionKey) != EosAttributes::Value(version)) {
        return Refusal{.code = HAYLEN_NET_FAILURE_CODE_VERSION_MISMATCH, .message = "The players of the lobby have another version of the app. Update the app on every device."};
    }
    if (EosAttributes::find(api, found, EosAttributes::kLockedKey) == EosAttributes::Value(true)) {
        return Refusal{.code = HAYLEN_NET_FAILURE_CODE_LOBBY_LOCKED, .message = "The owner of the lobby locked it."};
    }

    bool full = false;
    // clang-format off
    EosLobbySearch::readInfo(api, found, [&full](const EOS_LobbyDetails_Info& info) { full = info.AvailableSlots == 0; });
    // clang-format on
    if (full) {
        return Refusal{.code = HAYLEN_NET_FAILURE_CODE_LOBBY_FULL, .message = "The lobby is full."};
    }

    return std::nullopt;
}

EosLobby::Refusal EosLobby::describe(EOS_EResult result) const {
    switch (result) {
    case EOS_EResult::EOS_NotFound:
        return {.code = HAYLEN_NET_FAILURE_CODE_NOT_FOUND, .message = "The lobby is no longer there."};
    case EOS_EResult::EOS_Lobby_TooManyPlayers:
        return {.code = HAYLEN_NET_FAILURE_CODE_LOBBY_FULL, .message = "The lobby is full."};
    default:
        return {.message = "Epic Online Services did not let the user into the lobby: " + client.describe(result) + "."};
    }
}

// The holder hears that the user entered, then the owner, then every member with the user among them.
void EosLobby::enter() {
    entered = true;
    listen();
    reload();
    report(HAYLEN_NET_LOBBY_EVENT_KIND_ENTERED, client.getUser().product);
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
    EOS_Lobby_AddNotifyLobbyMemberUpdateReceivedOptions memberOptions{};
    memberOptions.ApiVersion = EOS_LOBBY_ADDNOTIFYLOBBYMEMBERUPDATERECEIVED_API_LATEST;
    memberUpdates = api.lobbyAddNotifyLobbyMemberUpdateReceived(client.getInterfaces().lobby, &memberOptions, this, &EosLobby::onMemberUpdated);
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
    if (memberUpdates != EOS_INVALID_NOTIFICATIONID) {
        client.getApi().lobbyRemoveNotifyLobbyMemberUpdateReceived(client.getInterfaces().lobby, std::exchange(memberUpdates, EOS_INVALID_NOTIFICATIONID));
    }
    if (memberStatuses != EOS_INVALID_NOTIFICATIONID) {
        client.getApi().lobbyRemoveNotifyLobbyMemberStatusReceived(client.getInterfaces().lobby, std::exchange(memberStatuses, EOS_INVALID_NOTIFICATIONID));
    }
    if (details != nullptr) {
        client.getApi().lobbyDetailsRelease(std::exchange(details, nullptr));
    }
}

// Writes a change of the lobby, reads it back once the service took it or refused it, and then calls `done`.
void EosLobby::update(const Write& write, std::function<void()> done) {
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

    write(api, modification);
    EOS_Lobby_UpdateLobbyOptions updateOptions{};
    updateOptions.ApiVersion = EOS_LOBBY_UPDATELOBBY_API_LATEST;
    updateOptions.LobbyModificationHandle = modification;
    // clang-format off
    void* waiting = client.await<EOS_Lobby_UpdateLobbyCallbackInfo>(group, [this, done = std::move(done)](const void*) {
        if (entered) {
            refresh();
        }
        if (done) {
            done();
        }
    });
    // clang-format on
    api.lobbyUpdateLobby(client.getInterfaces().lobby, &updateOptions, waiting, &EosClient::complete<EOS_Lobby_UpdateLobbyCallbackInfo>);
    api.lobbyModificationRelease(modification);
}

// The user writes its name, which the services show only by id, and its data into attributes of its own, with what else the same change of the lobby writes.
void EosLobby::writeMember(const EosAttributes& previous, const Write& also, std::function<void()> done) {
    // clang-format off
    update([this, &previous, &also](const EosApi& api, EOS_HLobbyModification modification) {
        const std::string key = kNameKey;
        const EosAttributes::Value value = client.getUser().name;
        const EOS_Lobby_AttributeData name = EosAttributes::describe(key, value);
        EOS_LobbyModification_AddMemberAttributeOptions options{};
        options.ApiVersion = EOS_LOBBYMODIFICATION_ADDMEMBERATTRIBUTE_API_LATEST;
        options.Attribute = &name;
        options.Visibility = EOS_ELobbyAttributeVisibility::EOS_LAT_PUBLIC;
        api.lobbyModificationAddMemberAttribute(modification, &options);
        memberData.writeMember(api, modification, previous);
        if (also) {
            also(api, modification);
        }
    }, std::move(done));
    // clang-format on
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

    // clang-format off
    EosLobbySearch::readInfo(client.getApi(), details, [this](const EOS_LobbyDetails_Info& info) { maxMembers = info.MaxMembers; });
    // clang-format on
    data = EosAttributes::load(client.getApi(), details);
    locked = EosAttributes::find(client.getApi(), details, EosAttributes::kLockedKey) == EosAttributes::Value(true);
}

// Tells the holder what changed since it heard of the lobby last.
void EosLobby::refresh() {
    const EosAttributes previous = data;
    const bool wasLocked = locked;
    reload();
    if (!data.isSame(previous)) {
        report(HAYLEN_NET_LOBBY_EVENT_KIND_DATA_CHANGED);
    }
    if (locked != wasLocked) {
        report(HAYLEN_NET_LOBBY_EVENT_KIND_LOCK_CHANGED);
    }

    const std::map<EOS_ProductUserId, EosAttributes> heard = told;
    for (const auto& [member, values] : heard) {
        if (!values.isSame(loadMember(member))) {
            report(HAYLEN_NET_LOBBY_EVENT_KIND_MEMBER_DATA_CHANGED, member);
        }
    }

    checkOwner();
}

EosAttributes EosLobby::loadMember(EOS_ProductUserId member) const {
    if (member == client.getUser().product) {
        return memberData;
    }

    return details != nullptr ? EosAttributes::loadMember(client.getApi(), details, member) : EosAttributes();
}

void EosLobby::report(std::uint32_t kind, EOS_ProductUserId member, const Refusal& refusal) {
    const std::string memberId = client.toText(member);
    const std::string name = getName(member);
    EosAttributes values = member != nullptr ? loadMember(member) : EosAttributes();
    if (kind == HAYLEN_NET_LOBBY_EVENT_KIND_JOINED || kind == HAYLEN_NET_LOBBY_EVENT_KIND_MEMBER_DATA_CHANGED) {
        told.insert_or_assign(member, values);
    } else if (kind == HAYLEN_NET_LOBBY_EVENT_KIND_LEFT) {
        told.erase(member);
    }

    HaylenNetLobbyEvent event{};
    event.header.type = HAYLEN_NET_LOBBY_EVENT_TYPE;
    event.kind = kind;
    event.lobby = Contract::text(id);
    event.member = Contract::text(memberId);
    event.name = Contract::text(name);
    event.maxMembers = maxMembers;
    event.data = data.view();
    event.code = refusal.code;
    event.message = Contract::text(refusal.message);
    event.memberData = values.view();
    event.locked = locked;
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

        lobby->refresh();
    });
    // clang-format on
}

void EOS_CALL EosLobby::onMemberUpdated(const EOS_Lobby_LobbyMemberUpdateReceivedCallbackInfo* info) {
    auto* lobby = static_cast<EosLobby*>(info->ClientData);
    // clang-format off
    lobby->client.protect("The update of a member of a lobby", [&]() {
        if (lobby->isThis(info->LobbyId)) {
            lobby->refresh();
        }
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

        // The user that is no longer inside hears that alone, since the service shows it nothing more of the lobby.
        if (info->CurrentStatus == EOS_ELobbyMemberStatus::EOS_LMS_CLOSED) {
            lobby->entered = false;
            lobby->report(HAYLEN_NET_LOBBY_EVENT_KIND_CLOSED, nullptr, {.message = "The owner closed the lobby."});
            return;
        }
        if (info->CurrentStatus == EOS_ELobbyMemberStatus::EOS_LMS_KICKED && info->TargetUserId == lobby->client.getUser().product) {
            lobby->entered = false;
            lobby->report(HAYLEN_NET_LOBBY_EVENT_KIND_CLOSED, nullptr, {.code = HAYLEN_NET_FAILURE_CODE_REMOVED, .message = "The owner removed the user from the lobby."});
            return;
        }

        const bool joins = info->CurrentStatus == EOS_ELobbyMemberStatus::EOS_LMS_JOINED;
        const bool leaves = !joins && info->CurrentStatus != EOS_ELobbyMemberStatus::EOS_LMS_PROMOTED;
        if (leaves) {
            lobby->told.erase(info->TargetUserId);
        }

        lobby->refresh();
        if (joins || leaves) {
            lobby->report(joins ? HAYLEN_NET_LOBBY_EVENT_KIND_JOINED : HAYLEN_NET_LOBBY_EVENT_KIND_LEFT, info->TargetUserId);
        }
    });
    // clang-format on
}

HaylenResult EosLobby::replaceData(void* self, HaylenVariant values, HaylenError* error) {
    auto* lobby = static_cast<EosLobby*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        std::optional<EosAttributes> read = EosAttributes::read(values);
        if (!read) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The data of a lobby of Epic Online Services is a table of texts, numbers and booleans.");
        }

        const HaylenResult checked = lobby->checkOwnership("Only the owner of a lobby of Epic Online Services changes its data.", error);
        if (checked == HAYLEN_RESULT_OK) {
            // clang-format off
            lobby->update([lobby, &read](const EosApi& api, EOS_HLobbyModification modification) { read->write(api, modification, lobby->data); }, nullptr);
            // clang-format on
        }

        return checked;
    });
}

HaylenResult EosLobby::replaceMemberData(void* self, HaylenVariant values, HaylenError* error) {
    auto* lobby = static_cast<EosLobby*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        std::optional<EosAttributes> read = EosAttributes::read(values);
        if (!read) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The data of a member of a lobby of Epic Online Services is a table of texts, numbers and booleans.");
        }
        if (!lobby->entered) {
            return Contract::fail(error, HAYLEN_RESULT_FAILED, "The user is not in the lobby, since it still joins or since the lobby ended.");
        }

        const EosAttributes previous = std::exchange(lobby->memberData, std::move(*read));
        lobby->writeMember(previous, nullptr, nullptr);
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult EosLobby::removeMember(void* self, HaylenString member, HaylenError* error) {
    auto* lobby = static_cast<EosLobby*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        const HaylenResult checked = lobby->checkOwnership("Only the owner of a lobby of Epic Online Services removes a member.", error);
        if (checked != HAYLEN_RESULT_OK) {
            return checked;
        }

        EOS_Lobby_KickMemberOptions options{};
        options.ApiVersion = EOS_LOBBY_KICKMEMBER_API_LATEST;
        options.LobbyId = lobby->id.c_str();
        options.LocalUserId = lobby->client.getUser().product;
        options.TargetUserId = lobby->findMember(Contract::view(member));
        if (options.TargetUserId == nullptr) {
            return Contract::fail(error, HAYLEN_RESULT_FAILED, "The lobby has no member with the id \"" + std::string(Contract::view(member)) + "\".");
        }

        void* waiting = lobby->client.await<EOS_Lobby_KickMemberCallbackInfo>(lobby->group, nullptr);
        lobby->client.getApi().lobbyKickMember(lobby->client.getInterfaces().lobby, &options, waiting, &EosClient::complete<EOS_Lobby_KickMemberCallbackInfo>);
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult EosLobby::transferOwnership(void* self, HaylenString member, HaylenError* error) {
    auto* lobby = static_cast<EosLobby*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        const HaylenResult checked = lobby->checkOwnership("Only the owner of a lobby of Epic Online Services hands it to another member.", error);
        if (checked != HAYLEN_RESULT_OK) {
            return checked;
        }

        EOS_Lobby_PromoteMemberOptions options{};
        options.ApiVersion = EOS_LOBBY_PROMOTEMEMBER_API_LATEST;
        options.LobbyId = lobby->id.c_str();
        options.LocalUserId = lobby->client.getUser().product;
        options.TargetUserId = lobby->findMember(Contract::view(member));
        if (options.TargetUserId == nullptr) {
            return Contract::fail(error, HAYLEN_RESULT_FAILED, "The lobby has no member with the id \"" + std::string(Contract::view(member)) + "\".");
        }

        void* waiting = lobby->client.await<EOS_Lobby_PromoteMemberCallbackInfo>(lobby->group, nullptr);
        lobby->client.getApi().lobbyPromoteMember(lobby->client.getInterfaces().lobby, &options, waiting, &EosClient::complete<EOS_Lobby_PromoteMemberCallbackInfo>);
        return HAYLEN_RESULT_OK;
    });
}

// No search finds a lobby that takes players by invitation alone, and the attribute keeps out whoever holds its id. The lobby keeps who finds it while it is open, so a new owner opens it as the first one did.
HaylenResult EosLobby::setLocked(void* self, bool value, HaylenError* error) {
    auto* lobby = static_cast<EosLobby*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        const HaylenResult checked = lobby->checkOwnership("Only the owner of a lobby of Epic Online Services locks it.", error);
        if (checked != HAYLEN_RESULT_OK) {
            return checked;
        }

        // clang-format off
        lobby->update([lobby, value](const EosApi& api, EOS_HLobbyModification modification) {
            const std::optional<EosAttributes::Value> kept = lobby->details != nullptr ? EosAttributes::find(api, lobby->details, EosAttributes::kPermissionKey) : std::nullopt;
            const auto* open = kept ? std::get_if<std::int64_t>(&*kept) : nullptr;
            EOS_LobbyModification_SetPermissionLevelOptions options{};
            options.ApiVersion = EOS_LOBBYMODIFICATION_SETPERMISSIONLEVEL_API_LATEST;
            options.PermissionLevel = value || open == nullptr ? EOS_ELobbyPermissionLevel::EOS_LPL_INVITEONLY : static_cast<EOS_ELobbyPermissionLevel>(*open);
            api.lobbyModificationSetPermissionLevel(modification, &options);
            EosAttributes::set(api, modification, EosAttributes::kLockedKey, value);
        }, nullptr);
        // clang-format on
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult EosLobby::checkOwnership(std::string_view denied, HaylenError* error) const {
    if (!entered) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, "The user is not in the lobby, since it still joins or since the lobby ended.");
    }
    if (owner != client.getUser().product) {
        return Contract::fail(error, HAYLEN_RESULT_DENIED, denied);
    }

    return HAYLEN_RESULT_OK;
}

EOS_ProductUserId EosLobby::findMember(std::string_view member) const {
    for (const auto& [known, values] : told) {
        if (client.toText(known) == member) {
            return known;
        }
    }

    return nullptr;
}

void EosLobby::leave() {
    EOS_Lobby_LeaveLobbyOptions options{};
    options.ApiVersion = EOS_LOBBY_LEAVELOBBY_API_LATEST;
    options.LocalUserId = client.getUser().product;
    options.LobbyId = id.c_str();
    void* waiting = client.await<EOS_Lobby_LeaveLobbyCallbackInfo>(0, nullptr);
    client.getApi().lobbyLeaveLobby(client.getInterfaces().lobby, &options, waiting, &EosClient::complete<EOS_Lobby_LeaveLobbyCallbackInfo>);
}

// The user leaves the lobby as the engine lets it go, and the leave completes on its own after the lobby is gone.
void EosLobby::release(void* self) {
    auto* lobby = static_cast<EosLobby*>(self);
    lobby->forget();
    if (lobby->entered && lobby->client.isRunning()) {
        lobby->leave();
    }

    delete lobby;
}

} // namespace epic_online_services_plugin
