#include "SteamLobbies.hpp"

#include <charconv>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Contract.hpp"
#include "LobbyData.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace steam_plugin {

const HaylenNetMatchmakerTable SteamLobbies::kTable{&SteamLobbies::hostLobby, &SteamLobbies::joinLobby, &SteamLobbies::joinOrHostLobby, &SteamLobbies::findLobbies};

ELobbyType SteamLobbies::readVisibility(std::uint32_t visibility) {
    switch (visibility) {
    case HAYLEN_NET_MATCHMAKER_VISIBILITY_FRIENDS:
        return k_ELobbyTypeFriendsOnly;
    case HAYLEN_NET_MATCHMAKER_VISIBILITY_PRIVATE:
        return k_ELobbyTypePrivate;
    default:
        return k_ELobbyTypePublic;
    }
}

std::optional<SteamLobby::Hosting> SteamLobbies::readHosting(const HaylenNetMatchmakerLobbyOptions& options) {
    std::optional<LobbyData> data = LobbyData::read(options.data);
    std::optional<LobbyData> memberData = LobbyData::read(options.memberData);
    if (!data || !memberData) {
        return std::nullopt;
    }

    return SteamLobby::Hosting{.type = readVisibility(options.visibility), .maxMembers = static_cast<int>(options.maxMembers), .data = std::move(*data), .memberData = std::move(*memberData), .version = std::string(Contract::view(options.appVersion))};
}

HaylenResult SteamLobbies::hostLobby(void* self, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error) {
    auto* lobbies = static_cast<SteamLobbies*>(self);
    haylen::core::ContractCallback held(events);
    return Contract::guard(error, [&]() -> HaylenResult {
        if (!lobbies->client.isRunning()) {
            return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, lobbies->client.getReason());
        }

        std::optional<SteamLobby::Hosting> hosting = readHosting(*options);
        if (!hosting) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The data of a Steam lobby and of its members are tables of texts, numbers and booleans.");
        }

        auto lobby = std::make_unique<SteamLobby>(lobbies->client, std::move(held));
        lobby->host(std::move(*hosting));
        *result = {&SteamLobby::kTable, lobby.release()};
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult SteamLobbies::joinLobby(void* self, HaylenString lobby, HaylenCallback events, const HaylenNetMatchmakerJoinOptions* options, HaylenObject* result, HaylenError* error) {
    auto* lobbies = static_cast<SteamLobbies*>(self);
    haylen::core::ContractCallback held(events);
    return Contract::guard(error, [&]() -> HaylenResult {
        if (!lobbies->client.isRunning()) {
            return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, lobbies->client.getReason());
        }

        const std::string_view text = Contract::view(lobby);
        std::uint64_t id = 0;
        const auto [end, failure] = std::from_chars(text.data(), text.data() + text.size(), id);
        if (failure != std::errc() || end != text.data() + text.size() || !CSteamID(id).IsLobby()) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The id \"" + std::string(text) + "\" names no Steam lobby. A Steam lobby takes the id that its host, a search or an invitation gives.");
        }

        std::optional<LobbyData> memberData = LobbyData::read(options->memberData);
        if (!memberData) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The data of a member of a Steam lobby is a table of texts, numbers and booleans.");
        }

        auto joined = std::make_unique<SteamLobby>(lobbies->client, std::move(held));
        joined->join(CSteamID(id), std::move(*memberData), std::string(Contract::view(options->appVersion)));
        *result = {&SteamLobby::kTable, joined.release()};
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult SteamLobbies::joinOrHostLobby(void* self, HaylenVariant filter, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error) {
    auto* lobbies = static_cast<SteamLobbies*>(self);
    haylen::core::ContractCallback held(events);
    return Contract::guard(error, [&]() -> HaylenResult {
        if (!lobbies->client.isRunning()) {
            return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, lobbies->client.getReason());
        }

        const std::optional<LobbyData> wanted = LobbyData::read(filter);
        std::optional<SteamLobby::Hosting> hosting = readHosting(*options);
        if (!wanted || !hosting) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The filter, the data of a Steam lobby and the data of its members are tables of texts, numbers and booleans.");
        }

        auto lobby = std::make_unique<SteamLobby>(lobbies->client, std::move(held));
        lobby->joinOrHost(*wanted, std::move(*hosting));
        *result = {&SteamLobby::kTable, lobby.release()};
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult SteamLobbies::findLobbies(void* self, const HaylenNetMatchmakerSearchOptions* options, HaylenCallback done, HaylenError* error) {
    auto* lobbies = static_cast<SteamLobbies*>(self);
    auto held = std::make_shared<haylen::core::ContractCallback>(done);
    return Contract::guard(error, [&]() -> HaylenResult {
        if (!lobbies->client.isRunning()) {
            return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, lobbies->client.getReason());
        }

        std::optional<LobbyData> wanted = LobbyData::read(options->filter);
        if (!wanted) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The filter of a search of Steam lobbies is a table of texts, numbers and booleans.");
        }

        ISteamMatchmaking* matchmaking = lobbies->client.getInterfaces().matchmaking;
        wanted->filter(*matchmaking);
        matchmaking->AddRequestLobbyListStringFilter(LobbyData::kVersionKey, std::string(Contract::view(options->appVersion)).c_str(), k_ELobbyComparisonEqual);
        // clang-format off
        lobbies->client.await(lobbies->group, matchmaking->RequestLobbyList(), LobbyMatchList_t::k_iCallback, [lobbies, held](const void* data, bool failed) {
            ISteamMatchmaking* found = lobbies->client.getInterfaces().matchmaking;
            const std::uint32_t count = failed ? 0 : static_cast<const LobbyMatchList_t*>(data)->m_nLobbiesMatching;
            std::vector<std::string> ids(count);
            std::vector<LobbyData> datas(count);
            std::vector<HaylenNetMatchmakerLobbyInfo> infos(count);
            for (std::uint32_t index = 0; index < count; ++index) {
                const CSteamID lobby = found->GetLobbyByIndex(static_cast<int>(index));
                ids[index] = std::to_string(lobby.ConvertToUint64());
                datas[index] = LobbyData::load(*found, lobby);
                infos[index].header.type = HAYLEN_NET_MATCHMAKER_LOBBY_INFO_TYPE;
                infos[index].id = Contract::text(ids[index]);
                infos[index].memberCount = static_cast<std::uint32_t>(found->GetNumLobbyMembers(lobby));
                infos[index].maxMembers = static_cast<std::uint32_t>(found->GetLobbyMemberLimit(lobby));
                infos[index].data = datas[index].view();
            }

            HaylenNetMatchmakerFound result{};
            result.header.type = HAYLEN_NET_MATCHMAKER_FOUND_TYPE;
            result.lobbies = infos.data();
            result.lobbiesCount = infos.size();
            result.message = Contract::text(failed ? "Steam did not search the lobbies. Check the connection of Steam and try again." : "");
            held->invoke(result.header);
        });
        // clang-format on
        return HAYLEN_RESULT_OK;
    });
}

} // namespace steam_plugin
