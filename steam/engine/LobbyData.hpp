#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <steam/steam_api.h>

#include <haylen/contract/HaylenContract.h>

namespace steam_plugin {

// The data of a lobby of the demo matchmaker, a map of texts, numbers and booleans, which searches filter by.
class LobbyData final {
  public:
    using Value = std::variant<bool, std::int64_t, double, std::string>;

    // Reads a map of texts, numbers and booleans, or null for an empty map, and answers nothing for any other value.
    [[nodiscard]] static std::optional<LobbyData> read(HaylenVariant value);

    // Reads the data that Steam holds for a lobby that the user is in or found.
    [[nodiscard]] static LobbyData load(ISteamMatchmaking& matchmaking, CSteamID lobby);

    // Writes every value into a lobby that the user owns, in place of the values that the lobby held in `previous`.
    void write(ISteamMatchmaking& matchmaking, CSteamID lobby, const LobbyData& previous) const;

    // Adds a filter of the next search for every value, which a lobby matches when it holds the same value under the same key.
    void filter(ISteamMatchmaking& matchmaking) const;

    // The data of a member travels as one text of JSON, since Steam lists no keys of a member.
    [[nodiscard]] std::string toText() const;
    [[nodiscard]] static LobbyData fromText(const std::string& text);

    // Answers whether both hold the same values under the same keys.
    [[nodiscard]] bool isSame(const LobbyData& other) const {
        return entries == other.entries;
    }

    // Answers the data as a variant that borrows from this object until its next change or its next view.
    [[nodiscard]] HaylenVariant view();

    // The keys of the plugin, which the data of the app never shows: the version of the app that hosts, whether the owner locked the lobby, the kinds of the values and, on a member, its data.
    static constexpr std::string_view kPrefix = "haylen.";
    static constexpr const char* kVersionKey = "haylen.appVersion";
    static constexpr const char* kLockedKey = "haylen.locked";
    static constexpr const char* kMemberKey = "haylen.member";

  private:
    [[nodiscard]] static std::optional<Value> readValue(const HaylenVariant& value);
    [[nodiscard]] static HaylenVariant viewOf(const Value& value);
    [[nodiscard]] static std::string encode(const Value& value);
    [[nodiscard]] static Value decode(const std::string& text, char kind);
    [[nodiscard]] static char getKind(const Value& value);

    static constexpr std::string_view kKindsKey = "haylen.kinds";

    std::map<std::string, Value> entries;
    std::vector<HaylenString> keys;
    std::vector<HaylenVariant> values;
};

} // namespace steam_plugin
