#include "EosLobbies.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Contract.hpp"
#include "EosAttributes.hpp"
#include "EosLobby.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace epic_online_services_plugin {

const HaylenNetMatchmakerTable EosLobbies::kTable{&EosLobbies::hostLobby, &EosLobbies::joinLobby, &EosLobbies::findLobbies};

EOS_ELobbyPermissionLevel EosLobbies::readVisibility(std::uint32_t visibility) {
    switch (visibility) {
    case HAYLEN_NET_MATCHMAKER_VISIBILITY_FRIENDS:
        return EOS_ELobbyPermissionLevel::EOS_LPL_JOINVIAPRESENCE;
    case HAYLEN_NET_MATCHMAKER_VISIBILITY_PRIVATE:
        return EOS_ELobbyPermissionLevel::EOS_LPL_INVITEONLY;
    default:
        return EOS_ELobbyPermissionLevel::EOS_LPL_PUBLICADVERTISED;
    }
}

HaylenResult EosLobbies::check(HaylenError* error) const {
    if (!client.isRunning()) {
        return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, client.getReason());
    }
    if (!client.isSignedIn()) {
        return Contract::fail(error, HAYLEN_RESULT_DENIED, "The lobbies of Epic Online Services need a user that signed in. Call \"epicOnlineServices.signInAsync\" first.");
    }

    return HAYLEN_RESULT_OK;
}

HaylenResult EosLobbies::hostLobby(void* self, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error) {
    auto* lobbies = static_cast<EosLobbies*>(self);
    haylen::core::ContractCallback held(events);
    return Contract::guard(error, [&]() -> HaylenResult {
        const HaylenResult checked = lobbies->check(error);
        if (checked != HAYLEN_RESULT_OK) {
            return checked;
        }

        std::optional<EosAttributes> data = EosAttributes::read(options->data);
        if (!data) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The data of a lobby of Epic Online Services is a table of texts, numbers and booleans.");
        }
        if (options->maxMembers > EOS_LOBBY_MAX_LOBBY_MEMBERS) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "A lobby of Epic Online Services holds at most " + std::to_string(EOS_LOBBY_MAX_LOBBY_MEMBERS) + " members.");
        }

        auto lobby = std::make_unique<EosLobby>(lobbies->client, std::move(held));
        lobby->host(readVisibility(options->visibility), options->maxMembers, std::move(*data));
        *result = {&EosLobby::kTable, lobby.release()};
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult EosLobbies::joinLobby(void* self, HaylenString lobby, HaylenCallback events, HaylenObject* result, HaylenError* error) {
    auto* lobbies = static_cast<EosLobbies*>(self);
    haylen::core::ContractCallback held(events);
    return Contract::guard(error, [&]() -> HaylenResult {
        const HaylenResult checked = lobbies->check(error);
        if (checked != HAYLEN_RESULT_OK) {
            return checked;
        }

        const std::string id(Contract::view(lobby));
        if (id.empty()) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "A lobby of Epic Online Services takes the id that its host, a search or an invitation gives.");
        }

        auto joined = std::make_unique<EosLobby>(lobbies->client, std::move(held));
        joined->join(id);
        *result = {&EosLobby::kTable, joined.release()};
        return HAYLEN_RESULT_OK;
    });
}

// Every search looks in the bucket of the plugin, and the filter narrows it to the lobbies that hold its values.
HaylenResult EosLobbies::findLobbies(void* self, HaylenVariant filter, HaylenCallback done, HaylenError* error) {
    auto* lobbies = static_cast<EosLobbies*>(self);
    auto held = std::make_shared<haylen::core::ContractCallback>(done);
    return Contract::guard(error, [&]() -> HaylenResult {
        const HaylenResult checked = lobbies->check(error);
        if (checked != HAYLEN_RESULT_OK) {
            return checked;
        }

        std::optional<EosAttributes> wanted = EosAttributes::read(filter);
        if (!wanted) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The filter of a search of lobbies of Epic Online Services is a table of texts, numbers and booleans.");
        }

        EosClient& client = lobbies->client;
        const EosApi& api = client.getApi();
        EOS_Lobby_CreateLobbySearchOptions searchOptions{};
        searchOptions.ApiVersion = EOS_LOBBY_CREATELOBBYSEARCH_API_LATEST;
        searchOptions.MaxResults = kMaxResults;
        EOS_HLobbySearch search = nullptr;
        if (api.lobbyCreateLobbySearch(client.getInterfaces().lobby, &searchOptions, &search) != EOS_EResult::EOS_Success) {
            return Contract::fail(error, HAYLEN_RESULT_FAILED, "Epic Online Services did not start a search of lobbies.");
        }

        // The search ends with the last holder of its handle, which a forgotten wait lets go too.
        // clang-format off
        const std::shared_ptr<EOS_LobbySearchHandle> owned(search, [functions = &api](EOS_HLobbySearch handle) {
            functions->lobbySearchRelease(handle);
        });
        // clang-format on
        const std::string bucketKey = EOS_LOBBY_SEARCH_BUCKET_ID;
        const EosAttributes::Value bucketValue = std::string(EosLobby::kBucket);
        const EOS_Lobby_AttributeData bucket = EosAttributes::describe(bucketKey, bucketValue);
        EOS_LobbySearch_SetParameterOptions bucketOptions{};
        bucketOptions.ApiVersion = EOS_LOBBYSEARCH_SETPARAMETER_API_LATEST;
        bucketOptions.Parameter = &bucket;
        bucketOptions.ComparisonOp = EOS_EComparisonOp::EOS_CO_EQUAL;
        api.lobbySearchSetParameter(search, &bucketOptions);
        wanted->filter(api, search);

        EOS_LobbySearch_FindOptions findOptions{};
        findOptions.ApiVersion = EOS_LOBBYSEARCH_FIND_API_LATEST;
        findOptions.LocalUserId = client.getUser().product;
        // clang-format off
        void* waiting = client.await<EOS_LobbySearch_FindCallbackInfo>(lobbies->group, [&client, owned, held](const void* data) {
            EOS_HLobbySearch search = owned.get();
            const auto& found = *static_cast<const EOS_LobbySearch_FindCallbackInfo*>(data);
            const EosApi& eos = client.getApi();
            const bool failed = found.ResultCode != EOS_EResult::EOS_Success && found.ResultCode != EOS_EResult::EOS_NotFound;
            EOS_LobbySearch_GetSearchResultCountOptions countOptions{};
            countOptions.ApiVersion = EOS_LOBBYSEARCH_GETSEARCHRESULTCOUNT_API_LATEST;
            const std::uint32_t count = failed ? 0 : eos.lobbySearchGetSearchResultCount(search, &countOptions);
            std::vector<std::string> ids;
            std::vector<EosAttributes> datas;
            std::vector<HaylenNetMatchmakerLobbyInfo> infos;
            ids.reserve(count);
            datas.reserve(count);
            for (std::uint32_t index = 0; index < count; ++index) {
                EOS_LobbySearch_CopySearchResultByIndexOptions copyOptions{};
                copyOptions.ApiVersion = EOS_LOBBYSEARCH_COPYSEARCHRESULTBYINDEX_API_LATEST;
                copyOptions.LobbyIndex = index;
                EOS_HLobbyDetails details = nullptr;
                if (eos.lobbySearchCopySearchResultByIndex(search, &copyOptions, &details) != EOS_EResult::EOS_Success) {
                    continue;
                }

                EOS_LobbyDetails_CopyInfoOptions infoOptions{};
                infoOptions.ApiVersion = EOS_LOBBYDETAILS_COPYINFO_API_LATEST;
                EOS_LobbyDetails_Info* info = nullptr;
                if (eos.lobbyDetailsCopyInfo(details, &infoOptions, &info) == EOS_EResult::EOS_Success && info != nullptr) {
                    ids.emplace_back(info->LobbyId);
                    datas.push_back(EosAttributes::load(eos, details));
                    HaylenNetMatchmakerLobbyInfo entry{};
                    entry.header.type = HAYLEN_NET_MATCHMAKER_LOBBY_INFO_TYPE;
                    entry.memberCount = info->MaxMembers - std::min(info->AvailableSlots, info->MaxMembers);
                    entry.maxMembers = info->MaxMembers;
                    infos.push_back(entry);
                    eos.lobbyDetailsInfoRelease(info);
                }
                eos.lobbyDetailsRelease(details);
            }

            for (std::size_t index = 0; index < infos.size(); ++index) {
                infos[index].id = Contract::text(ids[index]);
                infos[index].data = datas[index].view();
            }
            const std::string message = failed ? "Epic Online Services did not search the lobbies: " + client.describe(found.ResultCode) + "." : "";
            HaylenNetMatchmakerFound result{};
            result.header.type = HAYLEN_NET_MATCHMAKER_FOUND_TYPE;
            result.lobbies = infos.data();
            result.lobbiesCount = infos.size();
            result.message = Contract::text(message);
            held->invoke(result.header);
        });
        // clang-format on
        api.lobbySearchFind(search, &findOptions, waiting, &EosClient::complete<EOS_LobbySearch_FindCallbackInfo>);
        return HAYLEN_RESULT_OK;
    });
}

} // namespace epic_online_services_plugin
