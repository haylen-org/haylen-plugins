#include "DeviceLocationBridge.hpp"

#include <array>
#include <charconv>

namespace device_location {

DeviceLocationBridge::DeviceLocationBridge(const Services& value) : services(value) {}

DeviceLocationBridge::Json DeviceLocationBridge::parse(const HaylenPlatformNativeCallsCall& call) {
    return Json::parse(std::string_view(call.params.data, call.params.size), nullptr, false);
}

std::string_view DeviceLocationBridge::method(const HaylenPlatformNativeCallsCall& call) {
    return {call.method.data, call.method.size};
}

std::optional<double> DeviceLocationBridge::readNumber(const Json& params, const char* key) {
    if (!params.is_object()) {
        return std::nullopt;
    }
    const auto found = params.find(key);
    if (found == params.end() || !found->is_number()) {
        return std::nullopt;
    }
    return found->get<double>();
}

std::optional<bool> DeviceLocationBridge::readBool(const Json& params, const char* key) {
    if (!params.is_object()) {
        return std::nullopt;
    }
    const auto found = params.find(key);
    if (found == params.end() || !found->is_boolean()) {
        return std::nullopt;
    }
    return found->get<bool>();
}

std::optional<std::string> DeviceLocationBridge::readText(const Json& params, const char* key) {
    if (!params.is_object()) {
        return std::nullopt;
    }
    const auto found = params.find(key);
    if (found == params.end() || !found->is_string()) {
        return std::nullopt;
    }
    return found->get<std::string>();
}

std::optional<std::string_view> DeviceLocationBridge::describePermission(std::string_view permission) {
    if (permission == "location") {
        return "the location";
    }
    if (permission == "preciseLocation") {
        return "the precise location";
    }
    if (permission == "backgroundLocation") {
        return "the location in the background";
    }
    return std::nullopt;
}

std::string DeviceLocationBridge::refusal(std::string_view permission) {
    const std::string_view words = describePermission(permission).value_or("the location");
    return "The person has not allowed " + std::string(words) + ". Ask for it with \"deviceLocation.requestPermission('" + std::string(permission) + "')\", which shows the prompt of the system while the system still asks, or the person allows it in the settings of the system.";
}

DeviceLocationBridge::Json DeviceLocationBridge::failure(std::string_view message, std::string_view code) {
    return {{"message", message}, {"code", code}};
}

std::string DeviceLocationBridge::seconds(double value) {
    std::array<char, 32> digits{};
    const auto written = std::to_chars(digits.data(), digits.data() + digits.size(), value);
    return std::string(digits.data(), written.ptr);
}

void DeviceLocationBridge::succeed(std::uint64_t call, const Json& result) const {
    resolve(call, true, write(result));
}

void DeviceLocationBridge::fail(std::uint64_t call, std::string_view message, std::string_view code) const {
    resolve(call, false, write(failure(message, code)));
}

void DeviceLocationBridge::emit(std::string_view event, const Json& payload, Delivery delivery) const {
    const std::string json = write(payload);
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = text(event);
    sent.payload = text(json);
    sent.batched = delivery == Delivery::Batched;
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->emit(services.replies.self, &sent, nullptr);
}

void DeviceLocationBridge::resolve(std::uint64_t call, bool ok, std::string_view json) const {
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = ok;
    reply.value = text(json);
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->resolve(services.replies.self, &reply, nullptr);
}

HaylenString DeviceLocationBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

std::string DeviceLocationBridge::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

} // namespace device_location
