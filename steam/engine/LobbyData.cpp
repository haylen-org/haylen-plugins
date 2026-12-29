#include "LobbyData.hpp"

#include <array>
#include <cstddef>
#include <cstdlib>
#include <utility>

#include <nlohmann/json.hpp>

#include "Contract.hpp"

namespace steam_plugin {

std::optional<LobbyData> LobbyData::read(HaylenVariant value) {
    LobbyData data;
    if (value.kind == HAYLEN_VARIANT_NULL) {
        return data;
    }

    if (value.kind != HAYLEN_VARIANT_MAP) {
        return std::nullopt;
    }

    const HaylenVariantMap& map = value.value.map;
    for (std::size_t index = 0; index < map.count; ++index) {
        std::optional<Value> entry = readValue(map.values[index]);
        if (!entry) {
            return std::nullopt;
        }

        data.entries.insert_or_assign(std::string(Contract::view(map.keys[index])), std::move(*entry));
    }

    return data;
}

LobbyData LobbyData::load(ISteamMatchmaking& matchmaking, CSteamID lobby) {
    std::map<std::string, std::string> texts;
    const int count = matchmaking.GetLobbyDataCount(lobby);
    std::array<char, k_nMaxLobbyKeyLength> key{};
    std::vector<char> value(k_cubChatMetadataMax);
    for (int index = 0; index < count; ++index) {
        if (matchmaking.GetLobbyDataByIndex(lobby, index, key.data(), static_cast<int>(key.size()), value.data(), static_cast<int>(value.size()))) {
            texts.insert_or_assign(key.data(), value.data());
        }
    }

    const auto kindsText = texts.find(std::string(kKindsKey));
    const nlohmann::json kinds = kindsText == texts.end() ? nlohmann::json::object() : nlohmann::json::parse(kindsText->second, nullptr, false);
    LobbyData data;
    for (const auto& [name, text] : texts) {
        if (name.starts_with(kPrefix)) {
            continue;
        }

        const std::string kind = kinds.is_object() ? kinds.value(name, std::string("s")) : std::string("s");
        data.entries.insert_or_assign(name, decode(text, kind.empty() ? 's' : kind.front()));
    }

    return data;
}

void LobbyData::write(ISteamMatchmaking& matchmaking, CSteamID lobby, const LobbyData& previous) const {
    for (const auto& [name, value] : previous.entries) {
        if (!entries.contains(name)) {
            matchmaking.DeleteLobbyData(lobby, name.c_str());
        }
    }

    nlohmann::json kinds = nlohmann::json::object();
    for (const auto& [name, value] : entries) {
        matchmaking.SetLobbyData(lobby, name.c_str(), encode(value).c_str());
        kinds[name] = std::string(1, getKind(value));
    }

    matchmaking.SetLobbyData(lobby, std::string(kKindsKey).c_str(), kinds.dump().c_str());
}

// An integer filters as a number of Steam, and every other value as the text that the lobby holds.
void LobbyData::filter(ISteamMatchmaking& matchmaking) const {
    for (const auto& [name, value] : entries) {
        if (const auto* integer = std::get_if<std::int64_t>(&value)) {
            matchmaking.AddRequestLobbyListNumericalFilter(name.c_str(), static_cast<int>(*integer), k_ELobbyComparisonEqual);
        } else {
            matchmaking.AddRequestLobbyListStringFilter(name.c_str(), encode(value).c_str(), k_ELobbyComparisonEqual);
        }
    }
}

std::string LobbyData::toText() const {
    nlohmann::json object = nlohmann::json::object();
    for (const auto& [name, value] : entries) {
        // clang-format off
        std::visit([&object, &name](const auto& held) { object[name] = held; }, value);
        // clang-format on
    }

    return object.dump();
}

// A text that no player of the plugin wrote holds no data.
LobbyData LobbyData::fromText(const std::string& text) {
    LobbyData data;
    const nlohmann::json object = nlohmann::json::parse(text, nullptr, false);
    if (!object.is_object()) {
        return data;
    }

    for (const auto& [name, value] : object.items()) {
        if (value.is_boolean()) {
            data.entries.insert_or_assign(name, value.get<bool>());
        } else if (value.is_number_integer()) {
            data.entries.insert_or_assign(name, value.get<std::int64_t>());
        } else if (value.is_number()) {
            data.entries.insert_or_assign(name, value.get<double>());
        } else if (value.is_string()) {
            data.entries.insert_or_assign(name, value.get<std::string>());
        }
    }

    return data;
}

// The keys of a map run in ascending byte order, which the order of the entries already keeps.
HaylenVariant LobbyData::view() {
    keys.clear();
    values.clear();
    for (const auto& [key, value] : entries) {
        keys.push_back(Contract::text(key));
        values.push_back(viewOf(value));
    }

    HaylenVariant variant{};
    variant.kind = HAYLEN_VARIANT_MAP;
    variant.value.map = {keys.data(), values.data(), keys.size()};
    return variant;
}

std::optional<LobbyData::Value> LobbyData::readValue(const HaylenVariant& value) {
    switch (value.kind) {
    case HAYLEN_VARIANT_BOOL:
        return value.value.boolean;
    case HAYLEN_VARIANT_INTEGER:
        return value.value.integer;
    case HAYLEN_VARIANT_NUMBER:
        return value.value.number;
    case HAYLEN_VARIANT_STRING:
        return std::string(Contract::view(value.value.string));
    default:
        return std::nullopt;
    }
}

HaylenVariant LobbyData::viewOf(const Value& value) {
    HaylenVariant variant{};
    if (const auto* boolean = std::get_if<bool>(&value)) {
        variant.kind = HAYLEN_VARIANT_BOOL;
        variant.value.boolean = *boolean;
    } else if (const auto* integer = std::get_if<std::int64_t>(&value)) {
        variant.kind = HAYLEN_VARIANT_INTEGER;
        variant.value.integer = *integer;
    } else if (const auto* number = std::get_if<double>(&value)) {
        variant.kind = HAYLEN_VARIANT_NUMBER;
        variant.value.number = *number;
    } else {
        variant.kind = HAYLEN_VARIANT_STRING;
        variant.value.string = Contract::text(std::get<std::string>(value));
    }

    return variant;
}

std::string LobbyData::encode(const Value& value) {
    if (const auto* boolean = std::get_if<bool>(&value)) {
        return *boolean ? "true" : "false";
    }
    if (const auto* integer = std::get_if<std::int64_t>(&value)) {
        return std::to_string(*integer);
    }
    if (const auto* number = std::get_if<double>(&value)) {
        return nlohmann::json(*number).dump();
    }

    return std::get<std::string>(value);
}

LobbyData::Value LobbyData::decode(const std::string& text, char kind) {
    switch (kind) {
    case 'b':
        return text == "true";
    case 'i':
        return static_cast<std::int64_t>(std::strtoll(text.c_str(), nullptr, 10));
    case 'n':
        return std::strtod(text.c_str(), nullptr);
    default:
        return text;
    }
}

char LobbyData::getKind(const Value& value) {
    constexpr std::array<char, 4> kinds{'b', 'i', 'n', 's'};
    return kinds[value.index()];
}

} // namespace steam_plugin
