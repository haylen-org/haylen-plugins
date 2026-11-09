#include "MotionPlugin.hpp"

#include <utility>

namespace motion {

MotionPlugin::MotionPlugin(MotionBridge value) : bridge(std::move(value)), device(*this) {}

// The engine hands JSON text, which the plugin reads without exceptions.
void MotionPlugin::handle(const HaylenPlatformNativeCallsCall& call) {
    window.store(bridge.getWindow().handle);
    const std::string_view method(call.method.data, call.method.size);
    if (method == "motion.permission" || method == "motion.requestPermission") {
        device.permission(call.id);
        return;
    }

    const Json params = Json::parse(std::string_view(call.params.data, call.params.size), nullptr, false);
    if (method == "motion.watch") {
        watch(call.id, params);
    } else {
        start(call.id, params);
    }
}

void MotionPlugin::cancel(std::uint64_t call) {
    device.cancelWatch(call);
}

std::uint64_t MotionPlugin::getWindow() const {
    return window.load();
}

void MotionPlugin::succeed(std::uint64_t call, const Json& result) const {
    const std::string text = write(result);
    bridge.resolve(call, true, text);
}

void MotionPlugin::fail(std::uint64_t call, std::string_view message, std::string_view code) const {
    const std::string text = write({{"message", message}, {"code", code}});
    bridge.resolve(call, false, text);
}

void MotionPlugin::emit(std::string_view event, const Json& payload, MotionBridge::Delivery delivery) const {
    const std::string text = write(payload);
    bridge.emit(event, text, delivery);
}

void MotionPlugin::watch(std::uint64_t call, const Json& params) {
    const std::optional<std::int64_t> session = readSession(params);
    if (!session) {
        fail(call, "The call \"motion.watch\" needs the \"session\" that the Lua API of the plugin sends.", "invalidParams");
        return;
    }
    device.watch(call, *session);
}

void MotionPlugin::start(std::uint64_t call, const Json& params) {
    const std::optional<std::int64_t> session = readSession(params);
    const std::optional<double> rate = readNumber(params, "rate");
    std::vector<std::string> sensors = readNames(params, "sensors");
    if (!session || !rate || *rate <= 0 || sensors.empty()) {
        fail(call, "The call \"motion.start\" needs the \"session\", a \"rate\" above 0 and the \"sensors\" that the Lua API of the plugin sends.", "invalidParams");
        return;
    }
    device.start(call, *session, *rate, std::move(sensors));
}

std::optional<std::int64_t> MotionPlugin::readSession(const Json& params) {
    const std::optional<double> session = readNumber(params, "session");
    if (!session || *session < 1) {
        return std::nullopt;
    }
    return static_cast<std::int64_t>(*session);
}

std::optional<double> MotionPlugin::readNumber(const Json& params, const char* key) {
    if (!params.is_object()) {
        return std::nullopt;
    }
    const auto found = params.find(key);
    if (found == params.end() || !found->is_number()) {
        return std::nullopt;
    }
    return found->get<double>();
}

std::vector<std::string> MotionPlugin::readNames(const Json& params, const char* key) {
    std::vector<std::string> names;
    if (!params.is_object()) {
        return names;
    }
    const auto found = params.find(key);
    if (found == params.end() || !found->is_array()) {
        return names;
    }

    for (const Json& name : *found) {
        if (name.is_string()) {
            names.push_back(name.get<std::string>());
        }
    }
    return names;
}

std::string MotionPlugin::write(const Json& value) {
    return value.dump(-1, ' ', false, Json::error_handler_t::replace);
}

} // namespace motion
