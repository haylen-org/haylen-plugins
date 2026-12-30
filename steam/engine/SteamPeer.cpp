#include "SteamPeer.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <utility>

#include "Contract.hpp"

namespace steam_plugin {

const HaylenNetPeerTable SteamPeer::kTable{
    &SteamPeer::getLocalPlayer, &SteamPeer::getRole, &SteamPeer::getMaxMessageSize, &SteamPeer::send, &SteamPeer::receive, &SteamPeer::getStats, &SteamPeer::disconnect, &SteamPeer::release,
};

SteamPeer::SteamPeer(SteamClient& value, std::uint32_t mode, CSteamID room) : client(value), group(value.createGroup()), role(mode), lobby(room), local(value.getInterfaces().user->GetSteamID()) {
    listen();
    refresh();
}

// A session of Steam opens with the first message between two users, and the peer takes only the sessions of the players of its lobby.
void SteamPeer::listen() {
    // clang-format off
    client.listen(group, LobbyChatUpdate_t::k_iCallback, [this](const void* data) {
        if (static_cast<const LobbyChatUpdate_t*>(data)->m_ulSteamIDLobby == lobby.ConvertToUint64()) {
            refresh();
        }
    });
    client.listen(group, SteamNetworkingMessagesSessionRequest_t::k_iCallback, [this](const void* data) {
        const auto& request = *static_cast<const SteamNetworkingMessagesSessionRequest_t*>(data);
        if (players.contains(request.m_identityRemote.GetSteamID().GetAccountID())) {
            client.getInterfaces().messages->AcceptSessionWithUser(request.m_identityRemote);
        }
    });
    client.listen(group, SteamNetworkingMessagesSessionFailed_t::k_iCallback, [this](const void* data) {
        const auto& failed = *static_cast<const SteamNetworkingMessagesSessionFailed_t*>(data);
        removePlayer(failed.m_info.m_identityRemote.GetSteamID().GetAccountID());
    });
    // clang-format on
}

// The players follow the members of the lobby that the role of the peer reaches.
void SteamPeer::refresh() {
    ISteamMatchmaking* matchmaking = client.getInterfaces().matchmaking;
    std::vector<std::uint32_t> present;
    const int count = matchmaking->GetNumLobbyMembers(lobby);
    for (int index = 0; index < count; ++index) {
        const CSteamID member = matchmaking->GetLobbyMemberByIndex(lobby, index);
        if (member != local && reaches(member)) {
            present.push_back(member.GetAccountID());
            addPlayer(member);
        }
    }

    std::vector<std::uint32_t> gone;
    for (const auto& [player, entry] : players) {
        if (std::ranges::find(present, player) == present.end()) {
            gone.push_back(player);
        }
    }
    for (const std::uint32_t player : gone) {
        removePlayer(player);
    }
}

// Steam tells the request of a session once, which may come before the news that its player entered the lobby, so a player that joins takes the session that waits.
void SteamPeer::addPlayer(CSteamID member) {
    if (players.try_emplace(member.GetAccountID(), Player{member}).second) {
        client.getInterfaces().messages->AcceptSessionWithUser(identify(member));
        arrivals.push_back({HAYLEN_NET_PEER_EVENT_KIND_JOINED, member.GetAccountID(), 0, {}});
    }
}

void SteamPeer::removePlayer(std::uint32_t player) {
    const auto found = players.find(player);
    if (found == players.end()) {
        return;
    }

    client.getInterfaces().messages->CloseSessionWithUser(identify(found->second.id));
    players.erase(found);
    arrivals.push_back({HAYLEN_NET_PEER_EVENT_KIND_LEFT, player, 0, {}});
}

bool SteamPeer::reaches(CSteamID member) const {
    return role != HAYLEN_NET_PEER_ROLE_CLIENT || member == client.getInterfaces().matchmaking->GetLobbyOwner(lobby);
}

SteamNetworkingIdentity SteamPeer::identify(CSteamID member) {
    SteamNetworkingIdentity identity;
    identity.SetSteamID(member);
    return identity;
}

uint32_t SteamPeer::getLocalPlayer(void* self) {
    return static_cast<const SteamPeer*>(self)->local.GetAccountID();
}

uint32_t SteamPeer::getRole(void* self) {
    return static_cast<const SteamPeer*>(self)->role;
}

uint64_t SteamPeer::getMaxMessageSize(void*, uint32_t channel) {
    return channel == HAYLEN_NET_PEER_CHANNEL_UNRELIABLE ? kUnreliableSize : static_cast<std::uint64_t>(k_cbMaxSteamNetworkingSocketsMessageSizeSend);
}

// Each channel of the match is a channel of Steam of the same number. Steam delivers every reliable message in order, which also serves the reliable channel without order, and holds small reliable messages for a moment to join them into one packet.
HaylenResult SteamPeer::send(void* self, uint32_t player, uint32_t channel, HaylenBytes data, HaylenError* error) {
    auto* peer = static_cast<SteamPeer*>(self);
    const auto found = peer->players.find(player);
    if (found == peer->players.end()) {
        return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The player " + std::to_string(player) + " is not in the match.");
    }
    if (data.size > getMaxMessageSize(self, channel)) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The message is larger than the channel of Steam carries.");
    }

    const int flags = channel == HAYLEN_NET_PEER_CHANNEL_UNRELIABLE ? k_nSteamNetworkingSend_Unreliable : k_nSteamNetworkingSend_Reliable | k_nSteamNetworkingSend_AutoRestartBrokenSession;
    const EResult sent = peer->client.getInterfaces().messages->SendMessageToUser(identify(found->second.id), data.data, static_cast<std::uint32_t>(data.size), flags, static_cast<int>(channel));
    if (sent != k_EResultOK && channel != HAYLEN_NET_PEER_CHANNEL_UNRELIABLE) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, "Steam did not send the message to the player " + std::to_string(player) + ".");
    }

    found->second.sentBytes += data.size;
    return HAYLEN_RESULT_OK;
}

// The messages of every channel arrive in batches, after the players that joined and left, and the events point into the peer until the next read.
void SteamPeer::receive(void* self, HaylenSink events) {
    auto* peer = static_cast<SteamPeer*>(self);
    ISteamNetworkingMessages* steamMessages = peer->client.getInterfaces().messages;
    for (std::uint32_t channel = HAYLEN_NET_PEER_CHANNEL_RELIABLE_ORDERED; channel <= HAYLEN_NET_PEER_CHANNEL_UNRELIABLE; ++channel) {
        int count = 0;
        do {
            count = steamMessages->ReceiveMessagesOnChannel(static_cast<int>(channel), peer->messages.data(), kBatch);
            for (SteamNetworkingMessage_t* message : std::span(peer->messages.data(), static_cast<std::size_t>(std::max(count, 0)))) {
                const std::uint32_t player = message->m_identityPeer.GetSteamID().GetAccountID();
                const auto found = peer->players.find(player);
                if (found != peer->players.end()) {
                    const auto* bytes = static_cast<const std::uint8_t*>(message->m_pData);
                    found->second.receivedBytes += static_cast<std::uint64_t>(message->m_cbSize);
                    peer->arrivals.push_back({HAYLEN_NET_PEER_EVENT_KIND_RECEIVED, player, channel, std::vector<std::uint8_t>(bytes, bytes + message->m_cbSize)});
                }
                message->Release();
            }
        } while (count == kBatch);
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

HaylenResult SteamPeer::getStats(void* self, uint32_t player, HaylenNetPeerStats* result, HaylenError* error) {
    const auto* peer = static_cast<const SteamPeer*>(self);
    const auto found = peer->players.find(player);
    if (found == peer->players.end()) {
        return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The player " + std::to_string(player) + " is not in the match.");
    }

    SteamNetConnectionRealTimeStatus_t status{};
    peer->client.getInterfaces().messages->GetSessionConnectionInfo(identify(found->second.id), nullptr, &status);
    result->roundTrip = std::max(status.m_nPing, 0) / 1000.0;
    result->loss = status.m_flConnectionQualityLocal >= 0 ? 1.0F - status.m_flConnectionQualityLocal : 0.0F;
    result->sentBytes = found->second.sentBytes;
    result->receivedBytes = found->second.receivedBytes;
    return HAYLEN_RESULT_OK;
}

HaylenResult SteamPeer::disconnect(void* self, uint32_t player, HaylenError* error) {
    auto* peer = static_cast<SteamPeer*>(self);
    if (!peer->players.contains(player)) {
        return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The player " + std::to_string(player) + " is not in the match.");
    }

    peer->removePlayer(player);
    return HAYLEN_RESULT_OK;
}

void SteamPeer::release(void* self) {
    auto* peer = static_cast<SteamPeer*>(self);
    peer->client.forget(peer->group);
    for (const auto& [player, entry] : peer->players) {
        peer->client.getInterfaces().messages->CloseSessionWithUser(identify(entry.id));
    }

    delete peer;
}

} // namespace steam_plugin
