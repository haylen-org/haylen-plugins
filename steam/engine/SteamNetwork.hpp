#pragma once

#include "SteamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"

namespace steam_plugin {

// The transport `steam.Network`, which opens a peer of a match among the members of a Steam lobby that the user is in, as `net.newPeer("steam.Network", role, {lobby = id})` does in Lua.
class SteamNetwork final {
  public:
    static const HaylenNetTransportTable kTable;

    explicit SteamNetwork(SteamClient& value) : client(value) {}

  private:
    static HaylenResult open(void* self, uint32_t role, HaylenVariant options, HaylenObject* result, HaylenError* error);

    SteamClient& client;
};

} // namespace steam_plugin
