#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "SteamBridge.hpp"
#include "SteamClient.hpp"
#include "SteamReply.hpp"
#include "haylen/contract/HaylenContract.h"

namespace steam_plugin {

// The items of the Steam Workshop: the items that the user subscribed to, the search of the items of the app, the items that the user publishes and the mounts of installed items over the package of the app, whose content the app then loads by its paths like its own.
class SteamWorkshop final {
  public:
    using Json = nlohmann::json;

    static constexpr std::array<std::string_view, 9> kMethods{"workshopItems", "queryWorkshop", "subscribe", "unsubscribe", "downloadItem", "mountWorkshopItem", "unmountWorkshopItem", "createItem", "submitItem"};

    // The services of the engine that the mounts of items need.
    struct Services {
        HaylenObject mounts{};
        HaylenObject views{};
        HaylenOwner owner = 0;
    };

    SteamWorkshop(SteamClient& value, SteamBridge events, std::uint64_t owner, const Services& found);

    void run(std::string_view method, const Json& params, const SteamReply& reply);

  private:
    [[nodiscard]] Json getItems() const;
    [[nodiscard]] Json describe(PublishedFileId_t item) const;
    [[nodiscard]] static Json describe(const SteamUGCDetails_t& details);
    void query(const Json& params, const SteamReply& reply);
    void mount(PublishedFileId_t item, const SteamReply& reply);
    void removeMount(PublishedFileId_t item);
    void create(const SteamReply& reply);
    void submit(PublishedFileId_t item, const Json& params, const SteamReply& reply);
    void listen();
    [[nodiscard]] static EUGCQuery readSort(std::string_view name);
    [[nodiscard]] static ERemoteStoragePublishedFileVisibility readVisibility(std::string_view name);

    SteamClient& client;
    SteamBridge bridge;
    std::uint64_t group = 0;
    Services services;
    std::map<PublishedFileId_t, HaylenHandle> mounted;
};

} // namespace steam_plugin
