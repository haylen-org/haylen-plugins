#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "EosAttributes.hpp"
#include "EosClient.hpp"

namespace epic_online_services_plugin {

// A search of the lobbies of the plugin, which a filter with the version of the app or the id of one lobby narrows. Its handle ends with the last holder, which a forgotten wait lets go too.
class EosLobbySearch final {
  public:
    using Details = std::shared_ptr<EOS_LobbyDetailsHandle>;
    using Completion = std::function<void(EOS_EResult result, const EosLobbySearch& search)>;

    // The bucket that every lobby of the plugin lives in, so the lobbies of other tools of the same product stay apart.
    static constexpr const char* kBucket = "haylen";

    // Makes a search, which `isValid` tells apart from one that the SDK refused.
    EosLobbySearch(EosClient& value, std::uint32_t maxResults);

    [[nodiscard]] bool isValid() const {
        return handle != nullptr;
    }

    // Finds the lobbies that hold the values of the filter and whose players have the version of the app.
    void filter(const EosAttributes& wanted, const std::string& version) const;

    // Finds one lobby by its id.
    void setLobby(const std::string& id) const;

    // Runs the search and calls the completion once with how it ended, in the group of waits.
    void find(std::uint64_t group, Completion completion) const;

    [[nodiscard]] std::uint32_t getCount() const;

    // Answers what the search knows of a lobby that it found, or null.
    [[nodiscard]] Details getDetails(std::uint32_t index) const;

    // Calls the function with the info of a lobby while the SDK holds it, and answers false for a lobby without one.
    static bool readInfo(const EosApi& api, EOS_HLobbyDetails details, const std::function<void(const EOS_LobbyDetails_Info& info)>& read);

  private:
    EosClient* client;
    std::shared_ptr<EOS_LobbySearchHandle> handle;
};

} // namespace epic_online_services_plugin
