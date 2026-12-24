#include "EosNetwork.hpp"

#include <cstddef>
#include <string>
#include <string_view>

#include "Contract.hpp"
#include "EosPeer.hpp"

namespace epic_online_services_plugin {

const HaylenNetTransportTable EosNetwork::kTable{&EosNetwork::open};

HaylenResult EosNetwork::open(void* self, uint32_t role, HaylenVariant options, HaylenObject* result, HaylenError* error) {
    auto* network = static_cast<EosNetwork*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        if (!network->client.isRunning()) {
            return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, network->client.getReason());
        }
        if (!network->client.isSignedIn()) {
            return Contract::fail(error, HAYLEN_RESULT_DENIED, "The network of Epic Online Services needs a user that signed in. Call \"epicOnlineServices.signInAsync\" first.");
        }
        if (*network->busy) {
            return Contract::fail(error, HAYLEN_RESULT_DENIED, "One match of \"epic-online-services.Network\" runs at a time. Close the peer of the other match first.");
        }

        std::string_view lobby;
        if (options.kind == HAYLEN_VARIANT_MAP) {
            const HaylenVariantMap& map = options.value.map;
            for (std::size_t index = 0; index < map.count; ++index) {
                if (Contract::view(map.keys[index]) == "lobby" && map.values[index].kind == HAYLEN_VARIANT_STRING) {
                    lobby = Contract::view(map.values[index].value.string);
                }
            }
        }
        if (lobby.empty()) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The transport \"epic-online-services.Network\" takes the option \"lobby\" with the id of a lobby of Epic Online Services that the user entered.");
        }

        *result = {&EosPeer::kTable, new EosPeer(network->client, role, std::string(lobby), network->busy)};
        return HAYLEN_RESULT_OK;
    });
}

} // namespace epic_online_services_plugin
