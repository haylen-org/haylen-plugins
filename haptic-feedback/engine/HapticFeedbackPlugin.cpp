#include "HapticFeedbackPlugin.hpp"

#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#if defined(__APPLE__)
#include "MacTrackpad.hpp"
#endif

namespace haptic_feedback_plugin {

HapticFeedbackPlugin::HapticFeedbackPlugin(HapticFeedbackBridge value) : bridge(std::move(value)) {}

void HapticFeedbackPlugin::handle(const HaylenPlatformNativeCallsCall& call) const {
    const std::string_view method(call.method.data, call.method.size);
    if (method == "haptic-feedback.vibrate") {
        vibrate(call.id);
    } else if (method == "haptic-feedback.impact") {
        impact(call.id);
    } else if (method == "haptic-feedback.selection") {
        selection(call.id);
    } else {
        notification(call.id);
    }
}

void HapticFeedbackPlugin::cancel(std::uint64_t) const {}

void HapticFeedbackPlugin::vibrate(std::uint64_t call) const {
#if defined(__APPLE__)
    failUnsupported(call, "A Mac has no vibration motor.");
#elif defined(_WIN32)
    failUnsupported(call, "Windows gives apps no vibration motor.");
#else
    failUnsupported(call, "Linux gives apps no vibration motor.");
#endif
}

// A Mac plays one generic feedback for every strength of an impact, and only while a finger rests on a Force Touch trackpad, which the system does not tell an app.
void HapticFeedbackPlugin::impact(std::uint64_t call) const {
#if defined(__APPLE__)
    MacTrackpad::perform(MacTrackpad::Pattern::Generic);
    succeed(call);
#elif defined(_WIN32)
    failUnsupported(call, "Windows gives apps no haptic engine.");
#else
    failUnsupported(call, "Linux gives apps no haptic engine.");
#endif
}

void HapticFeedbackPlugin::selection(std::uint64_t call) const {
#if defined(__APPLE__)
    MacTrackpad::perform(MacTrackpad::Pattern::Alignment);
    succeed(call);
#elif defined(_WIN32)
    failUnsupported(call, "Windows gives apps no haptic engine.");
#else
    failUnsupported(call, "Linux gives apps no haptic engine.");
#endif
}

void HapticFeedbackPlugin::notification(std::uint64_t call) const {
#if defined(__APPLE__)
    failUnsupported(call, "The trackpad of a Mac has no feedback of a notification.");
#elif defined(_WIN32)
    failUnsupported(call, "Windows gives apps no haptic engine.");
#else
    failUnsupported(call, "Linux gives apps no haptic engine.");
#endif
}

void HapticFeedbackPlugin::succeed(std::uint64_t call) const {
    const std::string text = nlohmann::json(true).dump();
    bridge.resolve(call, true, text);
}

void HapticFeedbackPlugin::failUnsupported(std::uint64_t call, std::string_view message) const {
    const nlohmann::json failure = {{"message", message}, {"code", "unsupported"}};
    const std::string text = failure.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    bridge.resolve(call, false, text);
}

} // namespace haptic_feedback_plugin
