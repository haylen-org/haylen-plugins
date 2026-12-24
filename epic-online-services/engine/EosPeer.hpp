#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "EosClient.hpp"
#include "haylen/contract/c/HaylenNet.h"

namespace epic_online_services_plugin {

// A peer of a match over the peer-to-peer network of Epic Online Services, whose players are the members of one lobby, each named by a number that the peer derives from the id of the member. Packets travel to the product user of each player, through the relays of the service where no direct path opens, so no player shows an address. A member reaches every other member, a server every member and a client only the owner of the lobby, which hosts the match. The service carries packets of at most 1170 bytes, so the peer splits a reliable message into packets that arrive in order and joins them again, and measures the round trip and the loss with a ping of its own each second.
class EosPeer final {
  public:
    static const HaylenNetPeerTable kTable;

    EosPeer(EosClient& value, std::uint32_t mode, std::string room, std::shared_ptr<bool> running);
    EosPeer(const EosPeer&) = delete;
    EosPeer& operator=(const EosPeer&) = delete;

  private:
    // The largest reliable message, which travels in up to 226 packets.
    static constexpr std::uint64_t kReliableSize = 256 * 1024;
    static constexpr std::uint32_t kPacketSize = EOS_P2P_MAX_PACKET_SIZE;
    static constexpr std::uint8_t kControlChannel = 3;
    static constexpr std::uint8_t kPing = 0;
    static constexpr std::uint8_t kPong = 1;
    static constexpr std::size_t kPingWindow = 16;
    static constexpr std::chrono::seconds kPingInterval{1};

    using Clock = std::chrono::steady_clock;

    struct Player {
        EOS_ProductUserId id = nullptr;
        std::uint64_t sentBytes = 0;
        std::uint64_t receivedBytes = 0;
        std::uint32_t nextPing = 0;
        std::array<bool, kPingWindow> answered{};
        double roundTrip = 0;
        std::array<std::vector<std::uint8_t>, 2> partial;
    };

    struct Arrival {
        std::uint32_t kind = 0;
        std::uint32_t player = 0;
        std::uint32_t channel = 0;
        std::vector<std::uint8_t> data;
    };

    void listen();
    void refresh();
    void addPlayer(EOS_ProductUserId member);
    void removePlayer(std::uint32_t player);
    void ping();
    void read();
    void readControl(Player& entry, std::span<const std::uint8_t> packet);
    void readReliable(std::uint32_t player, Player& entry, std::uint8_t channel, std::span<const std::uint8_t> packet);
    [[nodiscard]] bool sendPacket(EOS_ProductUserId to, std::uint8_t channel, std::span<const std::uint8_t> packet, EOS_EPacketReliability reliability) const;
    [[nodiscard]] std::uint32_t findPlayer(EOS_ProductUserId member) const;
    [[nodiscard]] std::uint32_t getPlayerNumber(EOS_ProductUserId member) const;
    [[nodiscard]] static std::uint64_t hash(std::string_view text);

    static void EOS_CALL onClosed(const EOS_P2P_OnRemoteConnectionClosedInfo* info);
    static void EOS_CALL onMemberStatus(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo* info);

    static uint32_t getLocalPlayer(void* self);
    static uint32_t getRole(void* self);
    static uint64_t getMaxMessageSize(void* self, uint32_t channel);
    static HaylenResult send(void* self, uint32_t player, uint32_t channel, HaylenBytes data, HaylenError* error);
    static void receive(void* self, HaylenSink events);
    static HaylenResult getStats(void* self, uint32_t player, HaylenNetPeerStats* result, HaylenError* error);
    static HaylenResult disconnect(void* self, uint32_t player, HaylenError* error);
    static void release(void* self);

    EosClient& client;
    std::uint32_t role = 0;
    std::string lobby;
    std::shared_ptr<bool> busy;
    EOS_ProductUserId local = nullptr;
    EOS_P2P_SocketId socket{};
    EOS_NotificationId closings = EOS_INVALID_NOTIFICATIONID;
    EOS_NotificationId memberStatuses = EOS_INVALID_NOTIFICATIONID;
    Clock::time_point nextPing;
    std::map<std::uint32_t, Player> players;
    std::vector<Arrival> arrivals;
    std::vector<Arrival> reading;
    std::vector<std::uint8_t> packet;
};

} // namespace epic_online_services_plugin
