#include "EosPeer.hpp"

#include <algorithm>
#include <cstring>
#include <span>
#include <string>

#include "Contract.hpp"

namespace epic_online_services_plugin {

const HaylenNetPeerTable EosPeer::kTable{
    &EosPeer::getLocalPlayer, &EosPeer::getRole, &EosPeer::getMaxMessageSize, &EosPeer::send, &EosPeer::receive, &EosPeer::getStats, &EosPeer::disconnect, &EosPeer::release,
};

// The socket of the match takes its name from the lobby, so the packets of an earlier match of the same players never reach it.
EosPeer::EosPeer(EosClient& value, std::uint32_t mode, std::string room, std::shared_ptr<bool> running) : client(value), role(mode), lobby(std::move(room)), busy(std::move(running)), local(value.getUser().product), nextPing(Clock::now()), packet(kPacketSize) {
    *busy = true;
    const std::uint64_t code = hash(lobby);
    std::string name = "haylen";
    constexpr std::string_view kDigits = "0123456789abcdef";
    for (int shift = 60; shift >= 0; shift -= 4) {
        name.push_back(kDigits[(code >> shift) & 0xF]);
    }
    socket.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
    std::memcpy(socket.SocketName, name.c_str(), name.size() + 1);
    listen();
    refresh();
}

void EosPeer::listen() {
    const EosApi& api = client.getApi();
    EOS_P2P_AddNotifyPeerConnectionClosedOptions closedOptions{};
    closedOptions.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONCLOSED_API_LATEST;
    closedOptions.LocalUserId = local;
    closedOptions.SocketId = &socket;
    closings = api.p2pAddNotifyPeerConnectionClosed(client.getInterfaces().p2p, &closedOptions, this, &EosPeer::onClosed);
    EOS_Lobby_AddNotifyLobbyMemberStatusReceivedOptions statusOptions{};
    statusOptions.ApiVersion = EOS_LOBBY_ADDNOTIFYLOBBYMEMBERSTATUSRECEIVED_API_LATEST;
    memberStatuses = api.lobbyAddNotifyLobbyMemberStatusReceived(client.getInterfaces().lobby, &statusOptions, this, &EosPeer::onMemberStatus);
}

// The players follow the members of the lobby that the role of the peer reaches.
void EosPeer::refresh() {
    const EosApi& api = client.getApi();
    EOS_Lobby_CopyLobbyDetailsHandleOptions options{};
    options.ApiVersion = EOS_LOBBY_COPYLOBBYDETAILSHANDLE_API_LATEST;
    options.LobbyId = lobby.c_str();
    options.LocalUserId = local;
    EOS_HLobbyDetails details = nullptr;
    if (api.lobbyCopyLobbyDetailsHandle(client.getInterfaces().lobby, &options, &details) != EOS_EResult::EOS_Success) {
        details = nullptr;
    }

    std::vector<EOS_ProductUserId> present;
    if (details != nullptr) {
        EOS_LobbyDetails_GetLobbyOwnerOptions ownerOptions{};
        ownerOptions.ApiVersion = EOS_LOBBYDETAILS_GETLOBBYOWNER_API_LATEST;
        const EOS_ProductUserId owner = api.lobbyDetailsGetLobbyOwner(details, &ownerOptions);
        EOS_LobbyDetails_GetMemberCountOptions countOptions{};
        countOptions.ApiVersion = EOS_LOBBYDETAILS_GETMEMBERCOUNT_API_LATEST;
        const std::uint32_t count = api.lobbyDetailsGetMemberCount(details, &countOptions);
        for (std::uint32_t index = 0; index < count; ++index) {
            EOS_LobbyDetails_GetMemberByIndexOptions memberOptions{};
            memberOptions.ApiVersion = EOS_LOBBYDETAILS_GETMEMBERBYINDEX_API_LATEST;
            memberOptions.MemberIndex = index;
            const EOS_ProductUserId member = api.lobbyDetailsGetMemberByIndex(details, &memberOptions);
            if (member != local && (role != HAYLEN_NET_PEER_ROLE_CLIENT || member == owner)) {
                present.push_back(member);
            }
        }
        api.lobbyDetailsRelease(details);
    }

    std::vector<std::uint32_t> gone;
    for (const auto& [player, entry] : players) {
        if (std::ranges::find(present, entry.id) == present.end()) {
            gone.push_back(player);
        }
    }
    for (const std::uint32_t player : gone) {
        removePlayer(player);
    }
    for (const EOS_ProductUserId member : present) {
        addPlayer(member);
    }
}

// A connection that the peer accepts before the other side asks for it opens at once as the first packet arrives. Two members whose numbers collide keep only the first, which the log tells.
void EosPeer::addPlayer(EOS_ProductUserId member) {
    if (findPlayer(member) != 0) {
        return;
    }

    const std::uint32_t player = getPlayerNumber(member);
    if (players.contains(player) || player == getLocalPlayer(this)) {
        return;
    }

    EOS_P2P_AcceptConnectionOptions options{};
    options.ApiVersion = EOS_P2P_ACCEPTCONNECTION_API_LATEST;
    options.LocalUserId = local;
    options.RemoteUserId = member;
    options.SocketId = &socket;
    client.getApi().p2pAcceptConnection(client.getInterfaces().p2p, &options);
    Player entry;
    entry.id = member;
    players.emplace(player, std::move(entry));
    arrivals.push_back({HAYLEN_NET_PEER_EVENT_KIND_JOINED, player, 0, {}});
}

void EosPeer::removePlayer(std::uint32_t player) {
    const auto found = players.find(player);
    if (found == players.end()) {
        return;
    }

    // The SDK tells the closed connection while the call runs, which reads the players again, so the player leaves them first.
    const EOS_ProductUserId remote = found->second.id;
    players.erase(found);
    EOS_P2P_CloseConnectionOptions options{};
    options.ApiVersion = EOS_P2P_CLOSECONNECTION_API_LATEST;
    options.LocalUserId = local;
    options.RemoteUserId = remote;
    options.SocketId = &socket;
    client.getApi().p2pCloseConnection(client.getInterfaces().p2p, &options);
    arrivals.push_back({HAYLEN_NET_PEER_EVENT_KIND_LEFT, player, 0, {}});
}

// Each ping holds its number and the time it left, which the pong of the player sends back.
void EosPeer::ping() {
    const Clock::time_point now = Clock::now();
    if (now < nextPing) {
        return;
    }

    nextPing = now + kPingInterval;
    const auto sent = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count());
    for (auto& [player, entry] : players) {
        std::array<std::uint8_t, 13> message{};
        message[0] = kPing;
        std::memcpy(&message[1], &entry.nextPing, sizeof(entry.nextPing));
        std::memcpy(&message[5], &sent, sizeof(sent));
        entry.answered[entry.nextPing % kPingWindow] = false;
        ++entry.nextPing;
        static_cast<void>(sendPacket(entry.id, kControlChannel, message, EOS_EPacketReliability::EOS_PR_UnreliableUnordered));
    }
}

// Every packet of the user goes through the socket of the match, and a packet of another socket or of someone that is not a player is dropped.
void EosPeer::read() {
    const EosApi& api = client.getApi();
    EOS_P2P_GetNextReceivedPacketSizeOptions sizeOptions{};
    sizeOptions.ApiVersion = EOS_P2P_GETNEXTRECEIVEDPACKETSIZE_API_LATEST;
    sizeOptions.LocalUserId = local;
    sizeOptions.RequestedChannel = nullptr;
    std::uint32_t size = 0;
    while (api.p2pGetNextReceivedPacketSize(client.getInterfaces().p2p, &sizeOptions, &size) == EOS_EResult::EOS_Success) {
        EOS_P2P_ReceivePacketOptions receiveOptions{};
        receiveOptions.ApiVersion = EOS_P2P_RECEIVEPACKET_API_LATEST;
        receiveOptions.LocalUserId = local;
        receiveOptions.MaxDataSizeBytes = static_cast<std::uint32_t>(packet.size());
        receiveOptions.RequestedChannel = nullptr;
        EOS_ProductUserId from = nullptr;
        EOS_P2P_SocketId arrived{};
        std::uint8_t channel = 0;
        std::uint32_t written = 0;
        if (api.p2pReceivePacket(client.getInterfaces().p2p, &receiveOptions, &from, &arrived, &channel, packet.data(), &written) != EOS_EResult::EOS_Success) {
            return;
        }

        const std::uint32_t player = findPlayer(from);
        if (player == 0 || std::strncmp(arrived.SocketName, socket.SocketName, sizeof(socket.SocketName)) != 0) {
            continue;
        }

        Player& entry = players.at(player);
        const std::span<const std::uint8_t> bytes(packet.data(), written);
        entry.receivedBytes += written;
        if (channel == kControlChannel) {
            readControl(entry, bytes);
        } else if (channel == HAYLEN_NET_PEER_CHANNEL_UNRELIABLE) {
            arrivals.push_back({HAYLEN_NET_PEER_EVENT_KIND_RECEIVED, player, channel, std::vector<std::uint8_t>(bytes.begin(), bytes.end())});
        } else if (channel <= HAYLEN_NET_PEER_CHANNEL_RELIABLE_UNORDERED) {
            readReliable(player, entry, channel, bytes);
        }
    }
}

void EosPeer::readControl(Player& entry, std::span<const std::uint8_t> bytes) {
    if (bytes.size() != 13) {
        return;
    }

    if (bytes[0] == kPing) {
        std::array<std::uint8_t, 13> pong{};
        std::ranges::copy(bytes, pong.begin());
        pong[0] = kPong;
        static_cast<void>(sendPacket(entry.id, kControlChannel, pong, EOS_EPacketReliability::EOS_PR_UnreliableUnordered));
        return;
    }

    std::uint32_t number = 0;
    std::uint64_t sent = 0;
    std::memcpy(&number, &bytes[1], sizeof(number));
    std::memcpy(&sent, &bytes[5], sizeof(sent));
    if (entry.nextPing - number > kPingWindow) {
        return;
    }

    const auto now = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now().time_since_epoch()).count());
    entry.answered[number % kPingWindow] = true;
    entry.roundTrip = static_cast<double>(now - std::min(now, sent)) / 1'000'000.0;
}

// The first byte of every reliable packet tells whether more packets of the same message follow.
void EosPeer::readReliable(std::uint32_t player, Player& entry, std::uint8_t channel, std::span<const std::uint8_t> bytes) {
    if (bytes.empty()) {
        return;
    }

    std::vector<std::uint8_t>& partial = entry.partial[channel];
    if (partial.size() + bytes.size() - 1 > kReliableSize) {
        partial.clear();
        return;
    }

    partial.insert(partial.end(), bytes.begin() + 1, bytes.end());
    if (bytes[0] == 0) {
        arrivals.push_back({HAYLEN_NET_PEER_EVENT_KIND_RECEIVED, player, channel, std::exchange(partial, {})});
    }
}

bool EosPeer::sendPacket(EOS_ProductUserId to, std::uint8_t channel, std::span<const std::uint8_t> bytes, EOS_EPacketReliability reliability) const {
    EOS_P2P_SendPacketOptions options{};
    options.ApiVersion = EOS_P2P_SENDPACKET_API_LATEST;
    options.LocalUserId = local;
    options.RemoteUserId = to;
    options.SocketId = &socket;
    options.Channel = channel;
    options.DataLengthBytes = static_cast<std::uint32_t>(bytes.size());
    options.Data = bytes.data();
    options.bAllowDelayedDelivery = EOS_TRUE;
    options.Reliability = reliability;
    options.bDisableAutoAcceptConnection = EOS_FALSE;
    return client.getApi().p2pSendPacket(client.getInterfaces().p2p, &options) == EOS_EResult::EOS_Success;
}

std::uint32_t EosPeer::findPlayer(EOS_ProductUserId member) const {
    for (const auto& [player, entry] : players) {
        if (entry.id == member) {
            return player;
        }
    }

    return 0;
}

// The number of a player is a hash of the id of its member, so every peer of the match names it the same without a message.
std::uint32_t EosPeer::getPlayerNumber(EOS_ProductUserId member) const {
    const auto number = static_cast<std::uint32_t>(hash(client.toText(member)));
    return number == 0 ? 1 : number;
}

std::uint64_t EosPeer::hash(std::string_view text) {
    std::uint64_t value = 14695981039346656037ULL;
    for (const char character : text) {
        value ^= static_cast<std::uint8_t>(character);
        value *= 1099511628211ULL;
    }

    return value;
}

void EOS_CALL EosPeer::onClosed(const EOS_P2P_OnRemoteConnectionClosedInfo* info) {
    auto* peer = static_cast<EosPeer*>(info->ClientData);
    peer->client.protect("The end of a connection of a match", [&]() { peer->removePlayer(peer->findPlayer(info->RemoteUserId)); });
}

void EOS_CALL EosPeer::onMemberStatus(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo* info) {
    auto* peer = static_cast<EosPeer*>(info->ClientData);
    // clang-format off
    peer->client.protect("The change of a member of a match", [&]() {
        if (info->LobbyId != nullptr && peer->lobby == info->LobbyId) {
            peer->refresh();
        }
    });
    // clang-format on
}

uint32_t EosPeer::getLocalPlayer(void* self) {
    const auto* peer = static_cast<const EosPeer*>(self);
    return peer->getPlayerNumber(peer->local);
}

uint32_t EosPeer::getRole(void* self) {
    return static_cast<const EosPeer*>(self)->role;
}

uint64_t EosPeer::getMaxMessageSize(void*, uint32_t channel) {
    return channel == HAYLEN_NET_PEER_CHANNEL_UNRELIABLE ? kPacketSize : kReliableSize;
}

// An unreliable message is one packet, and a reliable one leaves in packets of the same channel that the service delivers in order.
HaylenResult EosPeer::send(void* self, uint32_t player, uint32_t channel, HaylenBytes data, HaylenError* error) {
    auto* peer = static_cast<EosPeer*>(self);
    const auto found = peer->players.find(player);
    if (found == peer->players.end()) {
        return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The player " + std::to_string(player) + " is not in the match.");
    }
    if (data.size > getMaxMessageSize(self, channel)) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The message is larger than the channel of Epic Online Services carries.");
    }

    const std::span<const std::uint8_t> bytes(static_cast<const std::uint8_t*>(data.data), data.size);
    if (channel == HAYLEN_NET_PEER_CHANNEL_UNRELIABLE) {
        static_cast<void>(peer->sendPacket(found->second.id, static_cast<std::uint8_t>(channel), bytes, EOS_EPacketReliability::EOS_PR_UnreliableUnordered));
        found->second.sentBytes += data.size;
        return HAYLEN_RESULT_OK;
    }

    constexpr std::size_t kChunk = kPacketSize - 1;
    std::size_t offset = 0;
    do {
        const std::size_t length = std::min(kChunk, bytes.size() - offset);
        peer->packet[0] = offset + length < bytes.size() ? 1 : 0;
        std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(offset), length, peer->packet.begin() + 1);
        if (!peer->sendPacket(found->second.id, static_cast<std::uint8_t>(channel), std::span(peer->packet.data(), length + 1), EOS_EPacketReliability::EOS_PR_ReliableOrdered)) {
            return Contract::fail(error, HAYLEN_RESULT_FAILED, "Epic Online Services did not send the message to the player " + std::to_string(player) + ".");
        }
        offset += length;
    } while (offset < bytes.size());

    found->second.sentBytes += data.size;
    return HAYLEN_RESULT_OK;
}

// The packets arrive after the players that joined and left, and the events point into the peer until the next read.
void EosPeer::receive(void* self, HaylenSink events) {
    auto* peer = static_cast<EosPeer*>(self);
    if (peer->client.isRunning()) {
        peer->ping();
        peer->read();
    }

    std::swap(peer->reading, peer->arrivals);
    peer->arrivals.clear();
    for (const Arrival& arrival : peer->reading) {
        HaylenNetPeerEvent event{};
        event.header.type = HAYLEN_NET_PEER_EVENT_TYPE;
        event.kind = arrival.kind;
        event.player = arrival.player;
        event.channel = arrival.channel;
        event.data = {arrival.data.data(), arrival.data.size()};
        events.write(events.user, &event);
    }
}

// The loss counts the pings of the window that got no pong, besides the newest, which may still be on its way.
HaylenResult EosPeer::getStats(void* self, uint32_t player, HaylenNetPeerStats* result, HaylenError* error) {
    const auto* peer = static_cast<const EosPeer*>(self);
    const auto found = peer->players.find(player);
    if (found == peer->players.end()) {
        return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The player " + std::to_string(player) + " is not in the match.");
    }

    const Player& entry = found->second;
    const std::uint32_t settled = entry.nextPing == 0 ? 0 : std::min<std::uint32_t>(entry.nextPing - 1, kPingWindow - 1);
    std::uint32_t lost = 0;
    for (std::uint32_t back = 2; back <= settled + 1; ++back) {
        lost += entry.answered[(entry.nextPing - back) % kPingWindow] ? 0 : 1;
    }
    result->roundTrip = entry.roundTrip;
    result->loss = settled == 0 ? 0.0F : static_cast<float>(lost) / static_cast<float>(settled);
    result->sentBytes = entry.sentBytes;
    result->receivedBytes = entry.receivedBytes;
    return HAYLEN_RESULT_OK;
}

HaylenResult EosPeer::disconnect(void* self, uint32_t player, HaylenError* error) {
    auto* peer = static_cast<EosPeer*>(self);
    if (!peer->players.contains(player)) {
        return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The player " + std::to_string(player) + " is not in the match.");
    }

    peer->removePlayer(player);
    return HAYLEN_RESULT_OK;
}

void EosPeer::release(void* self) {
    auto* peer = static_cast<EosPeer*>(self);
    *peer->busy = false;
    if (peer->client.isRunning()) {
        const EosApi& api = peer->client.getApi();
        api.p2pRemoveNotifyPeerConnectionClosed(peer->client.getInterfaces().p2p, peer->closings);
        api.lobbyRemoveNotifyLobbyMemberStatusReceived(peer->client.getInterfaces().lobby, peer->memberStatuses);
        EOS_P2P_CloseConnectionsOptions options{};
        options.ApiVersion = EOS_P2P_CLOSECONNECTIONS_API_LATEST;
        options.LocalUserId = peer->local;
        options.SocketId = &peer->socket;
        api.p2pCloseConnections(peer->client.getInterfaces().p2p, &options);
    }

    delete peer;
}

} // namespace epic_online_services_plugin
