#include "EosLobbySearch.hpp"

#include <utility>

namespace epic_online_services_plugin {

EosLobbySearch::EosLobbySearch(EosClient& value, std::uint32_t maxResults) : client(&value) {
    const EosApi& api = value.getApi();
    EOS_Lobby_CreateLobbySearchOptions options{};
    options.ApiVersion = EOS_LOBBY_CREATELOBBYSEARCH_API_LATEST;
    options.MaxResults = maxResults;
    EOS_HLobbySearch search = nullptr;
    if (api.lobbyCreateLobbySearch(value.getInterfaces().lobby, &options, &search) != EOS_EResult::EOS_Success) {
        return;
    }

    // clang-format off
    handle = std::shared_ptr<EOS_LobbySearchHandle>(search, [functions = &api](EOS_HLobbySearch owned) {
        functions->lobbySearchRelease(owned);
    });
    // clang-format on
}

void EosLobbySearch::filter(const EosAttributes& wanted, const std::string& version) const {
    const EosApi& api = client->getApi();
    EosAttributes::require(api, handle.get(), EOS_LOBBY_SEARCH_BUCKET_ID, std::string(kBucket));
    EosAttributes::require(api, handle.get(), EosAttributes::kVersionKey, version);
    wanted.filter(api, handle.get());
}

void EosLobbySearch::setLobby(const std::string& id) const {
    EOS_LobbySearch_SetLobbyIdOptions options{};
    options.ApiVersion = EOS_LOBBYSEARCH_SETLOBBYID_API_LATEST;
    options.LobbyId = id.c_str();
    client->getApi().lobbySearchSetLobbyId(handle.get(), &options);
}

void EosLobbySearch::find(std::uint64_t group, Completion completion) const {
    EOS_LobbySearch_FindOptions options{};
    options.ApiVersion = EOS_LOBBYSEARCH_FIND_API_LATEST;
    options.LocalUserId = client->getUser().product;
    // clang-format off
    void* waiting = client->await<EOS_LobbySearch_FindCallbackInfo>(group, [search = *this, completion = std::move(completion)](const void* data) {
        completion(static_cast<const EOS_LobbySearch_FindCallbackInfo*>(data)->ResultCode, search);
    });
    // clang-format on
    client->getApi().lobbySearchFind(handle.get(), &options, waiting, &EosClient::complete<EOS_LobbySearch_FindCallbackInfo>);
}

std::uint32_t EosLobbySearch::getCount() const {
    EOS_LobbySearch_GetSearchResultCountOptions options{};
    options.ApiVersion = EOS_LOBBYSEARCH_GETSEARCHRESULTCOUNT_API_LATEST;
    return client->getApi().lobbySearchGetSearchResultCount(handle.get(), &options);
}

EosLobbySearch::Details EosLobbySearch::getDetails(std::uint32_t index) const {
    const EosApi& api = client->getApi();
    EOS_LobbySearch_CopySearchResultByIndexOptions options{};
    options.ApiVersion = EOS_LOBBYSEARCH_COPYSEARCHRESULTBYINDEX_API_LATEST;
    options.LobbyIndex = index;
    EOS_HLobbyDetails details = nullptr;
    if (api.lobbySearchCopySearchResultByIndex(handle.get(), &options, &details) != EOS_EResult::EOS_Success) {
        return nullptr;
    }

    // clang-format off
    return Details(details, [functions = &api](EOS_HLobbyDetails owned) {
        functions->lobbyDetailsRelease(owned);
    });
    // clang-format on
}

bool EosLobbySearch::readInfo(const EosApi& api, EOS_HLobbyDetails details, const std::function<void(const EOS_LobbyDetails_Info& info)>& read) {
    EOS_LobbyDetails_CopyInfoOptions options{};
    options.ApiVersion = EOS_LOBBYDETAILS_COPYINFO_API_LATEST;
    EOS_LobbyDetails_Info* copied = nullptr;
    if (api.lobbyDetailsCopyInfo(details, &options, &copied) != EOS_EResult::EOS_Success || copied == nullptr) {
        return false;
    }

    // clang-format off
    const std::unique_ptr<EOS_LobbyDetails_Info, std::function<void(EOS_LobbyDetails_Info*)>> info(copied, [&api](EOS_LobbyDetails_Info* owned) {
        api.lobbyDetailsInfoRelease(owned);
    });
    // clang-format on
    read(*info);
    return true;
}

} // namespace epic_online_services_plugin
