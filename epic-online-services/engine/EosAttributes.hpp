#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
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

    // Reads the attributes of a lobby that the user is in or found.
    [[nodiscard]] static EosAttributes load(const EosApi& api, EOS_HLobbyDetails details);

    // Writes every value into a change of a lobby and removes the keys of `previous` that the data no longer holds.
    void write(const EosApi& api, EOS_HLobbyModification modification, const EosAttributes& previous) const;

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

  private:
    [[nodiscard]] static std::optional<Value> readValue(const HaylenVariant& value);
    [[nodiscard]] static std::optional<Value> readAttribute(const EOS_Lobby_AttributeData& data);
    [[nodiscard]] static HaylenVariant viewOf(const Value& value);

    std::map<std::string, Value> entries;
    std::vector<HaylenString> keys;
    std::vector<HaylenVariant> values;
};

} // namespace epic_online_services_plugin
