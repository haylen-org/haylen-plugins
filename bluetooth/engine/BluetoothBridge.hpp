#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "BluetoothFailure.hpp"
#include "BluetoothReplies.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace bluetooth_plugin {

// The way back to the app: the answers of calls, the events and the log lines of the plugin, written as JSON, so every method may run on any thread.
class BluetoothBridge final {
  public:
    using Json = nlohmann::json;

    // The services of the engine that the engine part hands the bridge.
    struct Services {
        HaylenObject log{};
    };

    // How the app receives an event: on its own, or in the one list of its name in each frame.
    enum class Delivery { Single, Batched };

    BluetoothBridge(std::shared_ptr<BluetoothReplies> engine, const Services& value);

    void succeed(std::uint64_t call, const Json& result) const;
    // Answers with a result whose JSON names the bytes as `{"$bytes": 0}`.
    void succeedWithBytes(std::uint64_t call, const Json& result, std::span<const std::uint8_t> bytes) const;
    void fail(std::uint64_t call, const BluetoothFailure& failure) const;
    void emit(std::string_view event, const Json& payload, Delivery delivery = Delivery::Single) const;
    // Sends an event whose payload names the bytes as `{"$bytes": 0}`.
    void emitWithBytes(std::string_view event, const Json& payload, std::span<const std::uint8_t> bytes, Delivery delivery = Delivery::Single) const;
    void log(HaylenCoreLogLevel level, std::string_view message) const;

  private:
    // The JSON of a value, with bytes that are not UTF-8 replaced, since the text crosses into the engine.
    [[nodiscard]] static std::string write(const Json& value);
    [[nodiscard]] static HaylenString text(std::string_view value);

    void resolve(std::uint64_t call, bool ok, const Json& value, std::span<const HaylenBytes> buffers) const;
    void send(std::string_view event, const Json& payload, Delivery delivery, std::span<const HaylenBytes> buffers) const;

    std::shared_ptr<BluetoothReplies> replies;
    Services services;
};

} // namespace bluetooth_plugin
