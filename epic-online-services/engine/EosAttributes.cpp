#include "EosAttributes.hpp"

#include <cstddef>
#include <utility>

#include "Contract.hpp"

namespace epic_online_services_plugin {

std::optional<EosAttributes> EosAttributes::read(HaylenVariant value) {
    EosAttributes attributes;
    if (value.kind == HAYLEN_VARIANT_NULL) {
        return attributes;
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

        attributes.entries.insert_or_assign(std::string(Contract::view(map.keys[index])), std::move(*entry));
    }

    return attributes;
}

EosAttributes EosAttributes::load(const EosApi& api, EOS_HLobbyDetails details) {
    EosAttributes attributes;
    EOS_LobbyDetails_GetAttributeCountOptions countOptions{};
    countOptions.ApiVersion = EOS_LOBBYDETAILS_GETATTRIBUTECOUNT_API_LATEST;
    const std::uint32_t count = api.lobbyDetailsGetAttributeCount(details, &countOptions);
    for (std::uint32_t index = 0; index < count; ++index) {
        EOS_LobbyDetails_CopyAttributeByIndexOptions copyOptions{};
        copyOptions.ApiVersion = EOS_LOBBYDETAILS_COPYATTRIBUTEBYINDEX_API_LATEST;
        copyOptions.AttrIndex = index;
        EOS_Lobby_Attribute* attribute = nullptr;
        if (api.lobbyDetailsCopyAttributeByIndex(details, &copyOptions, &attribute) != EOS_EResult::EOS_Success || attribute == nullptr) {
            continue;
        }

        attributes.take(api, attribute);
    }

    return attributes;
}

EosAttributes EosAttributes::loadMember(const EosApi& api, EOS_HLobbyDetails details, EOS_ProductUserId member) {
    EosAttributes attributes;
    EOS_LobbyDetails_GetMemberAttributeCountOptions countOptions{};
    countOptions.ApiVersion = EOS_LOBBYDETAILS_GETMEMBERATTRIBUTECOUNT_API_LATEST;
    countOptions.TargetUserId = member;
    const std::uint32_t count = api.lobbyDetailsGetMemberAttributeCount(details, &countOptions);
    for (std::uint32_t index = 0; index < count; ++index) {
        EOS_LobbyDetails_CopyMemberAttributeByIndexOptions copyOptions{};
        copyOptions.ApiVersion = EOS_LOBBYDETAILS_COPYMEMBERATTRIBUTEBYINDEX_API_LATEST;
        copyOptions.TargetUserId = member;
        copyOptions.AttrIndex = index;
        EOS_Lobby_Attribute* attribute = nullptr;
        if (api.lobbyDetailsCopyMemberAttributeByIndex(details, &copyOptions, &attribute) == EOS_EResult::EOS_Success && attribute != nullptr) {
            attributes.take(api, attribute);
        }
    }

    return attributes;
}

void EosAttributes::take(const EosApi& api, EOS_Lobby_Attribute* attribute) {
    if (attribute->Data != nullptr && attribute->Data->Key != nullptr && !std::string_view(attribute->Data->Key).starts_with(kPrefix)) {
        std::optional<Value> entry = readAttribute(*attribute->Data);
        if (entry) {
            entries.insert_or_assign(attribute->Data->Key, std::move(*entry));
        }
    }

    api.lobbyAttributeRelease(attribute);
}

std::optional<EosAttributes::Value> EosAttributes::find(const EosApi& api, EOS_HLobbyDetails details, const std::string& key) {
    EOS_LobbyDetails_CopyAttributeByKeyOptions options{};
    options.ApiVersion = EOS_LOBBYDETAILS_COPYATTRIBUTEBYKEY_API_LATEST;
    options.AttrKey = key.c_str();
    EOS_Lobby_Attribute* attribute = nullptr;
    if (api.lobbyDetailsCopyAttributeByKey(details, &options, &attribute) != EOS_EResult::EOS_Success || attribute == nullptr) {
        return std::nullopt;
    }

    std::optional<Value> found = attribute->Data != nullptr ? readAttribute(*attribute->Data) : std::nullopt;
    api.lobbyAttributeRelease(attribute);
    return found;
}

void EosAttributes::set(const EosApi& api, EOS_HLobbyModification modification, const std::string& key, const Value& value) {
    const EOS_Lobby_AttributeData data = describe(key, value);
    EOS_LobbyModification_AddAttributeOptions options{};
    options.ApiVersion = EOS_LOBBYMODIFICATION_ADDATTRIBUTE_API_LATEST;
    options.Attribute = &data;
    options.Visibility = EOS_ELobbyAttributeVisibility::EOS_LAT_PUBLIC;
    api.lobbyModificationAddAttribute(modification, &options);
}

void EosAttributes::require(const EosApi& api, EOS_HLobbySearch search, const std::string& key, const Value& value) {
    const EOS_Lobby_AttributeData data = describe(key, value);
    EOS_LobbySearch_SetParameterOptions options{};
    options.ApiVersion = EOS_LOBBYSEARCH_SETPARAMETER_API_LATEST;
    options.Parameter = &data;
    options.ComparisonOp = EOS_EComparisonOp::EOS_CO_EQUAL;
    api.lobbySearchSetParameter(search, &options);
}

void EosAttributes::write(const EosApi& api, EOS_HLobbyModification modification, const EosAttributes& previous) const {
    for (const auto& [key, value] : previous.entries) {
        if (entries.contains(key)) {
            continue;
        }

        EOS_LobbyModification_RemoveAttributeOptions options{};
        options.ApiVersion = EOS_LOBBYMODIFICATION_REMOVEATTRIBUTE_API_LATEST;
        options.Key = key.c_str();
        api.lobbyModificationRemoveAttribute(modification, &options);
    }

    for (const auto& [key, value] : entries) {
        set(api, modification, key, value);
    }
}

void EosAttributes::writeMember(const EosApi& api, EOS_HLobbyModification modification, const EosAttributes& previous) const {
    for (const auto& [key, value] : previous.entries) {
        if (entries.contains(key)) {
            continue;
        }

        EOS_LobbyModification_RemoveMemberAttributeOptions options{};
        options.ApiVersion = EOS_LOBBYMODIFICATION_REMOVEMEMBERATTRIBUTE_API_LATEST;
        options.Key = key.c_str();
        api.lobbyModificationRemoveMemberAttribute(modification, &options);
    }

    for (const auto& [key, value] : entries) {
        const EOS_Lobby_AttributeData data = describe(key, value);
        EOS_LobbyModification_AddMemberAttributeOptions options{};
        options.ApiVersion = EOS_LOBBYMODIFICATION_ADDMEMBERATTRIBUTE_API_LATEST;
        options.Attribute = &data;
        options.Visibility = EOS_ELobbyAttributeVisibility::EOS_LAT_PUBLIC;
        api.lobbyModificationAddMemberAttribute(modification, &options);
    }
}

void EosAttributes::filter(const EosApi& api, EOS_HLobbySearch search) const {
    for (const auto& [key, value] : entries) {
        require(api, search, key, value);
    }
}

// The keys of a map run in ascending byte order, which the order of the entries already keeps.
HaylenVariant EosAttributes::view() {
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

EOS_Lobby_AttributeData EosAttributes::describe(const std::string& key, const Value& value) {
    EOS_Lobby_AttributeData data{};
    data.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
    data.Key = key.c_str();
    if (const auto* boolean = std::get_if<bool>(&value)) {
        data.ValueType = EOS_EAttributeType::EOS_AT_BOOLEAN;
        data.Value.AsBool = *boolean ? EOS_TRUE : EOS_FALSE;
    } else if (const auto* integer = std::get_if<std::int64_t>(&value)) {
        data.ValueType = EOS_EAttributeType::EOS_AT_INT64;
        data.Value.AsInt64 = *integer;
    } else if (const auto* number = std::get_if<double>(&value)) {
        data.ValueType = EOS_EAttributeType::EOS_AT_DOUBLE;
        data.Value.AsDouble = *number;
    } else {
        data.ValueType = EOS_EAttributeType::EOS_AT_STRING;
        data.Value.AsUtf8 = std::get<std::string>(value).c_str();
    }

    return data;
}

std::optional<EosAttributes::Value> EosAttributes::readValue(const HaylenVariant& value) {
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

std::optional<EosAttributes::Value> EosAttributes::readAttribute(const EOS_Lobby_AttributeData& data) {
    switch (data.ValueType) {
    case EOS_EAttributeType::EOS_AT_BOOLEAN:
        return data.Value.AsBool == EOS_TRUE;
    case EOS_EAttributeType::EOS_AT_INT64:
        return static_cast<std::int64_t>(data.Value.AsInt64);
    case EOS_EAttributeType::EOS_AT_DOUBLE:
        return data.Value.AsDouble;
    case EOS_EAttributeType::EOS_AT_STRING:
        return std::string(data.Value.AsUtf8 != nullptr ? data.Value.AsUtf8 : "");
    default:
        return std::nullopt;
    }
}

HaylenVariant EosAttributes::viewOf(const Value& value) {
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

} // namespace epic_online_services_plugin
