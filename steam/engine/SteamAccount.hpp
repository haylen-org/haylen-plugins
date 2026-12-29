#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string_view>
#include <vector>

#include "SteamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractCallback.hpp"

namespace steam_plugin {

// The authenticator `steam.Account`, which signs in the user that Steam runs the app for and hands the server of the app a ticket for the Web API of Steam, which the server checks with Steam to know the account. The option `identity` names the service that the ticket is for, which the server checks too.
class SteamAccount final {
  public:
    static const HaylenNetAuthenticatorTable kTable;

    SteamAccount(SteamClient& value, std::uint64_t owner);

  private:
    void listen();
    [[nodiscard]] static std::string_view getCode(EResult result);

    static HaylenResult signIn(void* self, HaylenVariant options, HaylenCallback done, HaylenError* error);
    static HaylenResult signOut(void* self, HaylenError* error);

    SteamClient& client;
    std::uint64_t group = 0;
    std::map<HAuthTicket, std::shared_ptr<haylen::core::ContractCallback>> waiting;
    std::vector<HAuthTicket> tickets;
};

} // namespace steam_plugin
