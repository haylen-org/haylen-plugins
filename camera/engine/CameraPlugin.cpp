#include "CameraPlugin.hpp"

#include <limits>

namespace camera {

CameraPlugin::CameraPlugin(const Services& value) : services(value), camera(*this) {}

// The Lua API sends `camera.reset` as it loads, which stops a capture that an earlier app of the process left running.
void CameraPlugin::handle(const HaylenPlatformNativeCallsCall& call) {
    const std::string_view method(call.method.data, call.method.size);
    if (method == "camera.reset" || method == "camera.stop") {
        camera.stop(call.id);
    } else if (method == "camera.cameras") {
        camera.cameras(call.id);
    } else if (method == "camera.start") {
        camera.start(call.id, Json::parse(std::string_view(call.params.data, call.params.size), nullptr, false));
    } else if (method == "camera.takePhoto") {
        camera.takePhoto(call.id);
    } else if (method == "camera.permission") {
        camera.permission(call.id);
    } else {
        camera.requestPermission(call.id);
    }
}

// Every call of the camera answers within moments, so a call that the app gave up has nothing to stop.
void CameraPlugin::cancel(std::uint64_t) const {}

void CameraPlugin::succeed(std::uint64_t call, const Json& result, std::span<const HaylenBytes> buffers) const {
    const std::string json = write(result);
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.ok = true;
    reply.value = text(json);
    reply.buffers = buffers.data();
    reply.buffersCount = buffers.size();
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->resolve(services.replies.self, &reply, nullptr);
}

void CameraPlugin::fail(std::uint64_t call, std::string_view message, std::string_view code) const {
    const std::string json = write({{"message", message}, {"code", code}});
    HaylenPlatformNativeRepliesReply reply{};
    reply.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
    reply.id = call;
    reply.value = text(json);
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->resolve(services.replies.self, &reply, nullptr);
}

void CameraPlugin::emitStopped(std::string_view message) const {
    const std::string json = write({{"message", message}, {"code", "cameraFailed"}});
    HaylenPlatformNativeRepliesEvent sent{};
    sent.header.type = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
    sent.name = text("camera.stopped");
    sent.payload = text(json);
    static_cast<const HaylenPlatformNativeRepliesTable*>(services.replies.table)->emit(services.replies.self, &sent, nullptr);
}

HaylenObject CameraPlugin::openStream(HaylenPlatformStreamsPixelFormat format) const {
    HaylenPlatformStreamsVideoOptions options{};
    options.header.type = HAYLEN_PLATFORM_STREAMS_VIDEO_OPTIONS_TYPE;
    options.plugin = text("camera");
    options.name = text("camera");
    options.format = format;

    HaylenObject stream{};
    if (static_cast<const HaylenPlatformStreamsTable*>(services.streams.table)->openVideo(services.streams.self, &options, &stream, nullptr) != HAYLEN_RESULT_OK) {
        return {};
    }
    return stream;
}

void CameraPlugin::push(HaylenObject stream, const void* pixels, int width, int height, int stride, double timestamp) {
    HaylenPlatformVideoStreamFrame frame{};
    frame.header.type = HAYLEN_PLATFORM_VIDEO_STREAM_FRAME_TYPE;
    frame.pixels = {pixels, static_cast<std::size_t>(stride) * static_cast<std::size_t>(height)};
    frame.width = static_cast<std::uint32_t>(width);
    frame.height = static_cast<std::uint32_t>(height);
    frame.stride = static_cast<std::uint32_t>(stride);
    frame.timestamp = timestamp;
    static_cast<const HaylenPlatformVideoStreamTable*>(stream.table)->push(stream.self, &frame, nullptr);
}

CameraPlugin::Json CameraPlugin::describe(std::string_view id, std::string_view name, std::string_view facing) {
    return {{"id", id}, {"name", name}, {"facing", facing}};
}

std::optional<std::string> CameraPlugin::readText(const Json& params, const char* key) {
    const auto found = params.find(key);
    if (found == params.end() || !found->is_string()) {
        return std::nullopt;
    }
    return found->get<std::string>();
}

int CameraPlugin::readSize(const Json& params, const char* key, int fallback) {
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

std::string CameraPlugin::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

HaylenString CameraPlugin::text(std::string_view value) {
    return {value.data(), value.size()};
}

} // namespace camera
