#pragma once

#include <memory>

#include "EosClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"

namespace epic_online_services_plugin {

// The transport `epic-online-services.Network`, which opens a peer of a match among the members of a lobby of Epic Online Services that the user is in, as `net.newPeer("epic-online-services.Network", role, {lobby = id})` does in Lua. The packets of the SDK reach the user without naming the peer they are for, so one match runs at a time.
class EosNetwork final {
  public:
    static const HaylenNetTransportTable kTable;

    explicit EosNetwork(EosClient& value) : client(value) {}

  private:
    static HaylenResult open(void* self, uint32_t role, HaylenVariant options, HaylenObject* result, HaylenError* error);

    EosClient& client;
    std::shared_ptr<bool> busy = std::make_shared<bool>(false);
};

} // namespace epic_online_services_plugin
