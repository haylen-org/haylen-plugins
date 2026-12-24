#include "DeviceCameraBridge.hpp"

#include <utility>

#include <limits>

namespace device_camera_plugin {

DeviceCameraBridge::DeviceCameraBridge(std::shared_ptr<DeviceCameraReplies> engine, const Services& value) : replies(std::move(engine)), services(value) {}

void DeviceCameraBridge::succeed(std::uint64_t call, const Json& result, std::span<const HaylenBytes> buffers) const {
    const std::string json = write(result);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = true;
    reply.value = text(json);
    reply.buffers = buffers.data();
    reply.buffersCount = buffers.size();
    replies->resolve(reply);
}

void DeviceCameraBridge::fail(std::uint64_t call, std::string_view message, std::string_view code) const {
    const std::string json = write({{"message", message}, {"code", code}});
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.value = text(json);
    replies->resolve(reply);
}

void DeviceCameraBridge::emitStopped(std::string_view message) const {
    const std::string json = write({{"message", message}, {"code", "cameraFailed"}});
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = text("device-camera.stopped");
    sent.payload = text(json);
    replies->emit(sent);
}

bool DeviceCameraBridge::hasStreams() const {
    return services.streams.table != nullptr;
}

HaylenObject DeviceCameraBridge::openStream(HaylenPlatformStreamsPixelFormat format) const {
    HaylenPlatformStreamsVideoOptions options{};
    options.header.type = HAYLEN_PLATFORM_STREAMS_VIDEO_OPTIONS_TYPE;
    options.plugin = text("device-camera");
    options.name = text("camera");
    options.format = format;

    HaylenObject stream{};
    if (static_cast<const HaylenPlatformStreamsTable*>(services.streams.table)->openVideo(services.streams.self, &options, &stream, nullptr) != HAYLEN_RESULT_OK) {
        return {};
    }
    return stream;
}

void DeviceCameraBridge::push(HaylenObject stream, const void* pixels, int width, int height, int stride, double timestamp) {
    HaylenPlatformVideoStreamFrame frame{};
    frame.header.type = HAYLEN_PLATFORM_VIDEO_STREAM_FRAME_TYPE;
    frame.pixels = {pixels, static_cast<std::size_t>(stride) * static_cast<std::size_t>(height)};
    frame.width = static_cast<std::uint32_t>(width);
    frame.height = static_cast<std::uint32_t>(height);
    frame.stride = static_cast<std::uint32_t>(stride);
    frame.timestamp = timestamp;
    static_cast<const HaylenPlatformVideoStreamTable*>(stream.table)->push(stream.self, &frame, nullptr);
}

DeviceCameraBridge::Json DeviceCameraBridge::describe(std::string_view id, std::string_view name, std::string_view facing) {
    return {{"id", id}, {"name", name}, {"facing", facing}};
}

std::optional<std::string> DeviceCameraBridge::readText(const Json& params, const char* key) {
    const auto found = params.find(key);
    if (found == params.end() || !found->is_string()) {
        return std::nullopt;
    }
    return found->get<std::string>();
}

int DeviceCameraBridge::readSize(const Json& params, const char* key, int fallback) {
    const auto found = params.find(key);
    if (found == params.end() || !found->is_number()) {
        return fallback;
    }
    const double size = found->get<double>();
    if (size < 0 || size > static_cast<double>(std::numeric_limits<int>::max())) {
        return fallback;
    }
    return static_cast<int>(size);
}

std::string DeviceCameraBridge::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

HaylenString DeviceCameraBridge::text(std::string_view value) {
    return {value.data(), value.size()};
}

} // namespace device_camera_plugin
