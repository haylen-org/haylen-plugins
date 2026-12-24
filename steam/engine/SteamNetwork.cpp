#include "SteamNetwork.hpp"

#include <charconv>
#include <string>
#include <string_view>

#include "Contract.hpp"
#include "SteamPeer.hpp"

namespace steam_plugin {

const HaylenNetTransportTable SteamNetwork::kTable{&SteamNetwork::open};

HaylenResult SteamNetwork::open(void* self, uint32_t role, HaylenVariant options, HaylenObject* result, HaylenError* error) {
    auto* network = static_cast<SteamNetwork*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        if (!network->client.isRunning()) {
            return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, network->client.getReason());
        }

        std::string_view text;
        if (options.kind == HAYLEN_VARIANT_MAP) {
            const HaylenVariantMap& map = options.value.map;
            for (std::size_t index = 0; index < map.count; ++index) {
                if (Contract::view(map.keys[index]) == "lobby" && map.values[index].kind == HAYLEN_VARIANT_STRING) {
                    text = Contract::view(map.values[index].value.string);
                }
            }
        }

        std::uint64_t id = 0;
        const auto [end, failure] = std::from_chars(text.data(), text.data() + text.size(), id);
        if (text.empty() || failure != std::errc() || end != text.data() + text.size() || !CSteamID(id).IsLobby()) {
            return Contract::fail(error, HAYLEN_RESULT_INVALID, "The transport \"steam.Network\" takes the option \"lobby\" with the id of a Steam lobby that the user entered.");
        }

        *result = {&SteamPeer::kTable, new SteamPeer(network->client, role, CSteamID(id))};
        return HAYLEN_RESULT_OK;
    });
}

} // namespace steam_plugin
