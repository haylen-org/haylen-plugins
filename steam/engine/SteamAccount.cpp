#include "SteamAccount.hpp"

#include <string>
#include <string_view>
#include <utility>

#include "Contract.hpp"

namespace steam_plugin {

const HaylenNetAuthenticatorTable SteamAccount::kTable{&SteamAccount::signIn, &SteamAccount::signOut};

SteamAccount::SteamAccount(SteamClient& value, std::uint64_t owner) : client(value), group(owner) {
    listen();
}

void SteamAccount::listen() {
    // clang-format off
    client.listen(group, GetTicketForWebApiResponse_t::k_iCallback, [this](const void* data) {
        const auto& response = *static_cast<const GetTicketForWebApiResponse_t*>(data);
        const auto found = waiting.find(response.m_hAuthTicket);
        if (found == waiting.end()) {
            return;
        }

        const std::shared_ptr<haylen::core::ContractCallback> done = found->second;
        waiting.erase(found);
        const SteamClient::Interfaces& steam = client.getInterfaces();
        const std::string account = std::to_string(steam.user->GetSteamID().ConvertToUint64());
        const std::string name = steam.friends->GetPersonaName();
        const bool signedIn = response.m_eResult == k_EResultOK;
        HaylenNetAuthenticatorSignIn result{};
        result.header.type = HAYLEN_NET_AUTHENTICATOR_SIGN_IN_TYPE;
        result.account = Contract::text(signedIn ? std::string_view(account) : std::string_view());
        result.name = Contract::text(signedIn ? std::string_view(name) : std::string_view());
        result.ticket = signedIn ? HaylenBytes{response.m_rgubTicket, static_cast<std::size_t>(response.m_cubTicket)} : HaylenBytes{};
        result.code = Contract::text(signedIn ? "" : getCode(response.m_eResult));
        result.message = Contract::text(signedIn ? "" : "Steam gave no ticket for the account. Check that the user is online in Steam.");
        done->invoke(result.header);
    });
    // clang-format on
}

// What an app does about a sign-in that failed follows the code of the engine.
std::string_view SteamAccount::getCode(EResult result) {
    switch (result) {
    case k_EResultNoConnection:
    case k_EResultServiceUnavailable:
    case k_EResultTimeout:
        return "offline";
    case k_EResultBanned:
    case k_EResultAccessDenied:
        return "refused";
    case k_EResultExpired:
        return "sessionExpired";
    default:
        return "failed";
    }
}

HaylenResult SteamAccount::signIn(void* self, HaylenVariant options, HaylenCallback done, HaylenError* error) {
    auto* account = static_cast<SteamAccount*>(self);
    auto held = std::make_shared<haylen::core::ContractCallback>(done);
    return Contract::guard(error, [&]() -> HaylenResult {
        if (!account->client.isRunning()) {
            return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, account->client.getReason());
        }

        std::string identity;
        if (options.kind == HAYLEN_VARIANT_MAP) {
            const HaylenVariantMap& map = options.value.map;
            for (std::size_t index = 0; index < map.count; ++index) {
                if (Contract::view(map.keys[index]) == "identity" && map.values[index].kind == HAYLEN_VARIANT_STRING) {
                    identity = std::string(Contract::view(map.values[index].value.string));
                }
            }
        }

        const HAuthTicket ticket = account->client.getInterfaces().user->GetAuthTicketForWebApi(identity.empty() ? nullptr : identity.c_str());
        if (ticket == k_HAuthTicketInvalid) {
            return Contract::fail(error, HAYLEN_RESULT_FAILED, "Steam gave no ticket for the account. Check that the user is online in Steam.");
        }

        account->tickets.push_back(ticket);
        account->waiting.insert_or_assign(ticket, held);
        return HAYLEN_RESULT_OK;
    });
}

// Signing out cancels every ticket that the account handed out, so no server takes them any longer, and a sign-in that still waits for its ticket ends as cancelled.
HaylenResult SteamAccount::signOut(void* self, HaylenError*) {
    auto* account = static_cast<SteamAccount*>(self);
    if (account->client.isRunning()) {
        for (const HAuthTicket ticket : account->tickets) {
            account->client.getInterfaces().user->CancelAuthTicket(ticket);
        }
    }

    account->tickets.clear();
    HaylenNetAuthenticatorSignIn cancelled{};
    cancelled.header.type = HAYLEN_NET_AUTHENTICATOR_SIGN_IN_TYPE;
    cancelled.code = Contract::text("cancelled");
    const auto pending = std::exchange(account->waiting, {});
    for (const auto& [ticket, done] : pending) {
        account->client.protect("The listener of a sign-in", [&]() { done->invoke(cancelled.header); });
    }
    return HAYLEN_RESULT_OK;
}

} // namespace steam_plugin
