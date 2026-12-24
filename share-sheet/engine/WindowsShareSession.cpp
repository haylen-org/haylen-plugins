#include "WindowsShareSession.hpp"

#include <utility>

namespace share_sheet_plugin {

WindowsShareSession::WindowsShareSession(ShareSheetBridge value) : bridge(std::move(value)) {}

bool WindowsShareSession::isShowing() const {
    const std::scoped_lock lock(mutex);
    return showing.has_value();
}

std::optional<WindowsShareSession::Showing> WindowsShareSession::getShowing() const {
    const std::scoped_lock lock(mutex);
    return showing;
}

void WindowsShareSession::begin(Showing value) {
    const std::scoped_lock lock(mutex);
    cover = bridge.cover();
    showing = std::move(value);
    target.clear();
}

void WindowsShareSession::setTarget(std::string value) {
    const std::scoped_lock lock(mutex);
    target = std::move(value);
}

void WindowsShareSession::finish(std::uint64_t call, bool shared, std::string_view reported) {
    const std::scoped_lock lock(mutex);
    if (!showing || showing->call != call) {
        return;
    }
    end();
    bridge.finish(call, shared, target.empty() ? reported : std::string_view(target));
}

void WindowsShareSession::fail(std::uint64_t call, std::string_view message) {
    const std::scoped_lock lock(mutex);
    if (!showing || showing->call != call) {
        return;
    }
    end();
    bridge.fail(call, "failed", message);
}

void WindowsShareSession::close() {
    const std::scoped_lock lock(mutex);
    if (showing) {
        end();
    }
}

void WindowsShareSession::end() {
    showing.reset();
    ShareSheetBridge::release(std::exchange(cover, {}));
}

} // namespace share_sheet_plugin
