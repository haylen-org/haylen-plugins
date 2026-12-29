#include "EosLobbies.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Contract.hpp"
#include "EosAttributes.hpp"
#include "EosLobbySearch.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace epic_online_services_plugin {

const HaylenNetMatchmakerTable EosLobbies::kTable{&EosLobbies::hostLobby, &EosLobbies::joinLobby, &EosLobbies::joinOrHostLobby, &EosLobbies::findLobbies};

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

std::optional<EosLobby::Hosting> EosLobbies::readHosting(const HaylenNetMatchmakerLobbyOptions& options, std::string& failure) {
    std::optional<EosAttributes> data = EosAttributes::read(options.data);
    std::optional<EosAttributes> memberData = EosAttributes::read(options.memberData);
    if (!data || !memberData) {
        failure = "The data of a lobby of Epic Online Services and of its members are tables of texts, numbers and booleans.";
        return std::nullopt;
    }
    if (options.maxMembers > EOS_LOBBY_MAX_LOBBY_MEMBERS) {
        failure = "A lobby of Epic Online Services holds at most " + std::to_string(EOS_LOBBY_MAX_LOBBY_MEMBERS) + " members.";
        return std::nullopt;
    }

    return EosLobby::Hosting{.permission = readVisibility(options.visibility), .maxMembers = options.maxMembers, .data = std::move(*data), .memberData = std::move(*memberData), .version = std::string(Contract::view(options.appVersion))};
}

HaylenResult EosLobbies::hostLobby(void* self, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error) {
    auto* lobbies = static_cast<EosLobbies*>(self);
    haylen::core::ContractCallback held(events);
    return Contract::guard(error, [&]() -> HaylenResult {
        const HaylenResult checked = lobbies->check(error);
        if (checked != HAYLEN_RESULT_OK) {
            return checked;
        }

        std::string failure;
        std::optional<EosLobby::Hosting> hosting = readHosting(*options, failure);
        if (!hosting) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, failure);
        }

        auto lobby = std::make_unique<EosLobby>(lobbies->client, std::move(held));
        lobby->host(std::move(*hosting));
        *result = {&EosLobby::kTable, lobby.release()};
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult EosLobbies::joinLobby(void* self, HaylenString lobby, HaylenCallback events, const HaylenNetMatchmakerJoinOptions* options, HaylenObject* result, HaylenError* error) {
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

        std::optional<EosAttributes> memberData = EosAttributes::read(options->memberData);
        if (!memberData) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The data of a member of a lobby of Epic Online Services is a table of texts, numbers and booleans.");
        }

        auto joined = std::make_unique<EosLobby>(lobbies->client, std::move(held));
        joined->join(id, std::move(*memberData), std::string(Contract::view(options->appVersion)));
        *result = {&EosLobby::kTable, joined.release()};
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult EosLobbies::joinOrHostLobby(void* self, HaylenVariant filter, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error) {
    auto* lobbies = static_cast<EosLobbies*>(self);
    haylen::core::ContractCallback held(events);
    return Contract::guard(error, [&]() -> HaylenResult {
        const HaylenResult checked = lobbies->check(error);
        if (checked != HAYLEN_RESULT_OK) {
            return checked;
        }

        const std::optional<EosAttributes> wanted = EosAttributes::read(filter);
        if (!wanted) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The filter of a search of lobbies of Epic Online Services is a table of texts, numbers and booleans.");
        }

        std::string failure;
        std::optional<EosLobby::Hosting> hosting = readHosting(*options, failure);
        if (!hosting) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, failure);
        }

        auto lobby = std::make_unique<EosLobby>(lobbies->client, std::move(held));
        if (!lobby->joinOrHost(*wanted, std::move(*hosting))) {
            return Contract::fail(error, HAYLEN_RESULT_FAILED, "Epic Online Services did not start a search of lobbies.");
        }

        *result = {&EosLobby::kTable, lobby.release()};
        return HAYLEN_RESULT_OK;
    });
}

// Every search looks in the bucket of the plugin for the lobbies whose players have the version of the app, and the filter narrows it to those that hold its values.
HaylenResult EosLobbies::findLobbies(void* self, const HaylenNetMatchmakerSearchOptions* options, HaylenCallback done, HaylenError* error) {
    auto* lobbies = static_cast<EosLobbies*>(self);
    auto held = std::make_shared<haylen::core::ContractCallback>(done);
    return Contract::guard(error, [&]() -> HaylenResult {
        const HaylenResult checked = lobbies->check(error);
        if (checked != HAYLEN_RESULT_OK) {
            return checked;
        }

        const std::optional<EosAttributes> wanted = EosAttributes::read(options->filter);
        if (!wanted) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The filter of a search of lobbies of Epic Online Services is a table of texts, numbers and booleans.");
        }

        const EosLobbySearch search(lobbies->client, kMaxResults);
        if (!search.isValid()) {
            return Contract::fail(error, HAYLEN_RESULT_FAILED, "Epic Online Services did not start a search of lobbies.");
        }

        search.filter(*wanted, std::string(Contract::view(options->appVersion)));
        // clang-format off
        search.find(lobbies->group, [lobbies, held](EOS_EResult ended, const EosLobbySearch& found) {
            const EosApi& api = lobbies->client.getApi();
            const bool failed = ended != EOS_EResult::EOS_Success && ended != EOS_EResult::EOS_NotFound;
            const std::uint32_t count = failed ? 0 : found.getCount();
            std::vector<std::string> ids;
            std::vector<EosAttributes> datas;
            std::vector<HaylenNetMatchmakerLobbyInfo> infos;
            for (std::uint32_t index = 0; index < count; ++index) {
                const EosLobbySearch::Details details = found.getDetails(index);
                if (details == nullptr) {
                    continue;
                }

                EosLobbySearch::readInfo(api, details.get(), [&](const EOS_LobbyDetails_Info& info) {
                    if (info.AvailableSlots == 0) {
                        return;
                    }

                    ids.emplace_back(info.LobbyId);
                    datas.push_back(EosAttributes::load(api, details.get()));
                    HaylenNetMatchmakerLobbyInfo entry{};
                    entry.header.type = HAYLEN_NET_MATCHMAKER_LOBBY_INFO_TYPE;
                    entry.memberCount = info.MaxMembers - std::min(info.AvailableSlots, info.MaxMembers);
                    entry.maxMembers = info.MaxMembers;
                    infos.push_back(entry);
                });
            }

            for (std::size_t index = 0; index < infos.size(); ++index) {
                infos[index].id = Contract::text(ids[index]);
                infos[index].data = datas[index].view();
            }

            const std::string message = failed ? "Epic Online Services did not search the lobbies: " + lobbies->client.describe(ended) + "." : "";
            HaylenNetMatchmakerFound result{};
            result.header.type = HAYLEN_NET_MATCHMAKER_FOUND_TYPE;
            result.lobbies = infos.data();
            result.lobbiesCount = infos.size();
            result.message = Contract::text(message);
            held->invoke(result.header);
        });
        // clang-format on
        return HAYLEN_RESULT_OK;
    });
}

} // namespace epic_online_services_plugin
