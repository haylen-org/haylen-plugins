#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "DeviceLocationReplies.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace device_location_plugin {

// The engine as the desktop half of the Device Location plugin talks to it: the calls it answers and the events it sends with JSON payloads through the replies of the engine that the part joined, from any thread, the parameters of the calls it reads, and the methods and the sentences that every desktop shares.
class DeviceLocationBridge final {
  public:
    using Json = nlohmann::json;

    // How the app receives an event: on its own, or in the one list of its name in each frame.
    enum class Delivery { Single, Batched };

    static constexpr std::array<std::string_view, 6> kMethods{"device-location.reset", "device-location.current", "device-location.watch", "device-location.stop", "device-location.permission", "device-location.requestPermission"};
    static constexpr std::string_view kLocationOff = "The location of the device is turned off. The person turns it on in the settings of the system.";

    // The bridge shares the replies with the engine part, so a copy that a callback of the system holds stays valid after the part stopped.
    explicit DeviceLocationBridge(std::shared_ptr<DeviceLocationReplies> value);

    // Reads the parameters of a call, which are discarded JSON when the text is not JSON.
    [[nodiscard]] static Json parse(const HaylenPlatformNativeCallsCall& call);
    [[nodiscard]] static std::string_view method(const HaylenPlatformNativeCallsCall& call);
    [[nodiscard]] static std::optional<double> readNumber(const Json& params, const char* key);
    [[nodiscard]] static std::optional<bool> readBool(const Json& params, const char* key);
    [[nodiscard]] static std::optional<std::string> readText(const Json& params, const char* key);

    // The words of a permission of the plugin, such as "the precise location" for `preciseLocation`, or nothing for a name that the plugin does not own.
    [[nodiscard]] static std::optional<std::string_view> describePermission(std::string_view permission);
    // The sentence of a call that needs a permission that the person has not allowed.
    [[nodiscard]] static std::string refusal(std::string_view permission);
    [[nodiscard]] static Json failure(std::string_view message, std::string_view code);
    // A count of seconds as the shortest text that reads back as the same number.
    [[nodiscard]] static std::string seconds(double value);

    void succeed(std::uint64_t call, const Json& result) const;
    void fail(std::uint64_t call, std::string_view message, std::string_view code) const;
    void emit(std::string_view event, const Json& payload, Delivery delivery = Delivery::Single) const;

  private:
    // The JSON of a value, with bytes that are not UTF-8 replaced, since the text crosses into the engine.
    [[nodiscard]] static std::string write(const Json& value);
    void resolve(std::uint64_t call, bool ok, std::string_view json) const;

    [[nodiscard]] static HaylenString text(std::string_view value);

    std::shared_ptr<DeviceLocationReplies> replies;
};

} // namespace device_location_plugin
