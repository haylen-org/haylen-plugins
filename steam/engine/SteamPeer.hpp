#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "SteamClient.hpp"
#include "haylen/contract/c/HaylenNet.h"

namespace steam_plugin {

// A peer of a match over the network of Steam, whose players are the members of one Steam lobby, each named by the account number of its Steam id. Messages travel through the relays of Steam to the Steam id of each player, so no player opens a port or shows an address, and Steam joins the small messages of a channel into packets of its own. A member reaches every other member, a server every member and a client only the owner of the lobby, which hosts the match.
class SteamPeer final {
  public:
    static const HaylenNetPeerTable kTable;

    SteamPeer(SteamClient& value, std::uint32_t mode, CSteamID room);
    SteamPeer(const SteamPeer&) = delete;
    SteamPeer& operator=(const SteamPeer&) = delete;

  private:
    // The largest message of an unreliable channel that one packet of Steam carries, so the loss of a packet never drops a part of a larger message.
    static constexpr std::uint64_t kUnreliableSize = 1200;
    static constexpr int kBatch = 64;

    struct Player {
        CSteamID id;
        std::uint64_t sentBytes = 0;
        std::uint64_t receivedBytes = 0;
    };

    struct Arrival {
        std::uint32_t kind = 0;
        std::uint32_t player = 0;
        std::uint32_t channel = 0;
        std::vector<std::uint8_t> data;
    };

    void listen();
    void refresh();
    void addPlayer(CSteamID member);
    void removePlayer(std::uint32_t player);
    [[nodiscard]] bool reaches(CSteamID member) const;
    [[nodiscard]] static SteamNetworkingIdentity identify(CSteamID member);

    static uint32_t getLocalPlayer(void* self);
    static uint32_t getRole(void* self);
    static uint64_t getMaxMessageSize(void* self, uint32_t channel);
    static HaylenResult send(void* self, uint32_t player, uint32_t channel, HaylenBytes data, HaylenError* error);
    static void receive(void* self, HaylenSink events);
    static HaylenResult getStats(void* self, uint32_t player, HaylenNetPeerStats* result, HaylenError* error);
    static HaylenResult disconnect(void* self, uint32_t player, HaylenError* error);
    static void release(void* self);

    SteamClient& client;
    std::uint64_t group = 0;
    std::uint32_t role = 0;
    CSteamID lobby;
    CSteamID local;
    std::map<std::uint32_t, Player> players;
    std::vector<Arrival> arrivals;
    std::vector<Arrival> reading;
    std::array<SteamNetworkingMessage_t*, kBatch> messages{};
};

} // namespace steam_plugin
