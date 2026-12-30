#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "DeviceMicrophoneReplies.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace device_microphone_plugin {

// The way back to the app: the answers and the events go through the replies of the engine that the part joined, from any thread, until that engine stops, and the samples go into the audio streams of the process. A copy that a callback of the system holds stays valid after the part stopped.
class DeviceMicrophoneBridge final {
  public:
    using Json = nlohmann::json;

    // The services of the process that the engine part hands the bridge once. An embedded app has no streams, so their object is empty there.
    struct Services {
        HaylenObject streams{};
    };

    // The failure of a use of the microphone that the person or the system refused.
    static constexpr std::string_view kRefusal = "The person has not allowed the microphone. Ask for it with \"deviceMicrophone.requestPermissionAsync('microphone')\", which shows the prompt of the system while the system still asks, or the person allows it in the settings of the system.";

    DeviceMicrophoneBridge(std::shared_ptr<DeviceMicrophoneReplies> engine, const Services& value);

    void succeed(std::uint64_t call, const Json& result) const;
    // Fails the call, with what the failure tells besides its code in `data`, such as the libraries that the system lacks under `missing`.
    void fail(std::uint64_t call, std::string_view message, std::string_view code, const Json& data = nullptr) const;
    void emit(std::string_view event, const Json& payload) const;

    [[nodiscard]] bool hasStreams() const;
    // Opens the audio stream of mono floats with the name and the rate, whose ring holds one second, or returns an object without a table when it does not open.
    [[nodiscard]] HaylenObject openStream(std::string_view name, int sampleRate) const;
    // Writes frames of mono floats into the stream from the one thread that records.
    static void push(HaylenObject stream, const void* samples, std::size_t frames);

  private:
    [[nodiscard]] static std::string write(const Json& value);
    [[nodiscard]] static HaylenString text(std::string_view value);

    void resolve(std::uint64_t call, bool ok, const Json& value) const;

    std::shared_ptr<DeviceMicrophoneReplies> replies;
    Services services;
};

} // namespace device_microphone_plugin
