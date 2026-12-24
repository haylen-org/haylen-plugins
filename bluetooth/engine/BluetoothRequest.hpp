#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "haylen/contract/HaylenContract.h"

namespace bluetooth_plugin {

// A call of the app with copies of its parameters, which the handler reads on the frame thread so the work can run later on a thread of the plugin.
struct BluetoothRequest {
    enum class Kind { Scan, StopScan, Connect, Disconnect, Services, Characteristics, Read, Write, Subscribe, Unsubscribe, Permission };

    // The methods of the plugin with the kind of request each one makes.
    static constexpr std::array<std::pair<std::string_view, Kind>, 12> kMethods{{
        {"bluetooth.scan", Kind::Scan},
        {"bluetooth.stopScan", Kind::StopScan},
        {"bluetooth.connect", Kind::Connect},
        {"bluetooth.disconnect", Kind::Disconnect},
        {"bluetooth.services", Kind::Services},
        {"bluetooth.characteristics", Kind::Characteristics},
        {"bluetooth.read", Kind::Read},
        {"bluetooth.write", Kind::Write},
        {"bluetooth.subscribe", Kind::Subscribe},
        {"bluetooth.unsubscribe", Kind::Unsubscribe},
        {"bluetooth.permission", Kind::Permission},
        {"bluetooth.requestPermission", Kind::Permission},
    }};

    Kind kind = Kind::Permission;
    std::uint64_t call = 0;
    std::string id;
    std::string service;
    std::string characteristic;
    std::vector<std::string> services;
    double seconds = 0;
    bool response = false;
    std::vector<std::uint8_t> value;

    // The names of the methods of `kMethods`.
    [[nodiscard]] static consteval std::array<std::string_view, kMethods.size()> names() {
        std::array<std::string_view, kMethods.size()> result{};
        for (std::size_t index = 0; index < kMethods.size(); ++index) {
            result[index] = kMethods[index].first;
        }
        return result;
    }

    // The kind of a method of `kMethods`, the only methods whose handlers the plugin adds.
    [[nodiscard]] static Kind kindOf(std::string_view method);

    // Reads the parameters that the method of `requested` needs, as `source/init.lua` sends them, and throws a `BluetoothFailure` with the code `invalidParams` for one that is missing or of another type.
    [[nodiscard]] static BluetoothRequest parse(Kind requested, std::uint64_t requestCall, std::string_view paramsJson, std::span<const HaylenBytes> buffers);

  private:
    using Json = nlohmann::json;

    [[nodiscard]] static std::string readText(const Json& params, const char* key);
    [[nodiscard]] static std::vector<std::string> readUuids(const Json& params);
    [[nodiscard]] static double readSeconds(const Json& params);
    [[nodiscard]] static bool readFlag(const Json& params, const char* key);
    [[nodiscard]] static std::vector<std::uint8_t> readBytes(const Json& params, const char* key, std::span<const HaylenBytes> buffers);
};

} // namespace bluetooth_plugin
