#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <haylen/contract/HaylenContract.h>

#include "EosApi.hpp"

namespace epic_online_services_plugin {

// The data of a lobby of Epic Online Services, a map of texts, numbers and booleans that the lobby holds as typed attributes, which searches filter by.
class EosAttributes final {
  public:
    using Value = std::variant<bool, std::int64_t, double, std::string>;

    // Reads a map of texts, numbers and booleans, or null for an empty map, and answers nothing for any other value.
    [[nodiscard]] static std::optional<EosAttributes> read(HaylenVariant value);

    // Reads the attributes of a lobby that the user is in or found, and those of one of its members, without the ones of the plugin, whose keys start with `kPrefix`.
    [[nodiscard]] static EosAttributes load(const EosApi& api, EOS_HLobbyDetails details);
    [[nodiscard]] static EosAttributes loadMember(const EosApi& api, EOS_HLobbyDetails details, EOS_ProductUserId member);

    // Reads one attribute of a lobby, or answers nothing for a key that the lobby lacks.
    [[nodiscard]] static std::optional<Value> find(const EosApi& api, EOS_HLobbyDetails details, const std::string& key);

    // Writes one attribute into a change of a lobby.
    static void set(const EosApi& api, EOS_HLobbyModification modification, const std::string& key, const Value& value);

    // Adds a parameter of a search that a lobby matches when it holds the same value under the key.
    static void require(const EosApi& api, EOS_HLobbySearch search, const std::string& key, const Value& value);

    // Writes every value into a change of a lobby and removes the keys of `previous` that the data no longer holds.
    void write(const EosApi& api, EOS_HLobbyModification modification, const EosAttributes& previous) const;
    void writeMember(const EosApi& api, EOS_HLobbyModification modification, const EosAttributes& previous) const;

    // Adds a parameter of a search for every value, which a lobby matches when it holds the same value under the same key.
    void filter(const EosApi& api, EOS_HLobbySearch search) const;

    // Answers whether both hold the same values under the same keys.
    [[nodiscard]] bool isSame(const EosAttributes& other) const {
        return entries == other.entries;
    }

    // Answers the data as a variant that borrows from this object until its next change or its next view.
    [[nodiscard]] HaylenVariant view();

    // Answers the attribute of the SDK for a value, which borrows the key and the text of the value.
    [[nodiscard]] static EOS_Lobby_AttributeData describe(const std::string& key, const Value& value);
    static EOS_Lobby_AttributeData describe(const std::string& key, Value&& value) = delete;
    static EOS_Lobby_AttributeData describe(std::string&& key, const Value& value) = delete;

    // The keys of the plugin: the version of the app that hosts, whether the owner locked the lobby and who finds it while it is open.
    static constexpr std::string_view kPrefix = "haylen.";
    static constexpr const char* kVersionKey = "haylen.appVersion";
    static constexpr const char* kLockedKey = "haylen.locked";
    static constexpr const char* kPermissionKey = "haylen.permission";

  private:
    // Keeps the value of an attribute that the SDK handed over and lets it go.
    void take(const EosApi& api, EOS_Lobby_Attribute* attribute);
    [[nodiscard]] static std::optional<Value> readValue(const HaylenVariant& value);
    [[nodiscard]] static std::optional<Value> readAttribute(const EOS_Lobby_AttributeData& data);
    [[nodiscard]] static HaylenVariant viewOf(const Value& value);

    std::map<std::string, Value> entries;
    std::vector<HaylenString> keys;
    std::vector<HaylenVariant> values;
};

} // namespace epic_online_services_plugin
