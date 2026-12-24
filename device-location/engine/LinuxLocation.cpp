#include "LinuxLocation.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <system_error>
#include <utility>

#include <dbus/dbus.h>

#include "GeoClueSession.hpp"

namespace device_location_plugin {

LinuxLocation::LinuxLocation(DeviceLocationBridge value) : bridge(std::move(value)), threaded(dbus_threads_init_default() != 0) {}

LinuxLocation::~LinuxLocation() {
    std::unique_lock lock(mutex);
    watching = false;
    requests.clear();
    stopping = true;
    wake.notify_one();
    lock.unlock();

    if (worker.joinable()) {
        worker.join();
    }
}

// A reset and a stop end only what the thread of GeoClue started, and every other call needs D-Bus to serve threads. GeoClue asks the person when a client starts and tells nothing before, so a check and a request answer the same, for every permission of the plugin.
void LinuxLocation::handle(const HaylenPlatformNativeCallsCall& call) {
    const std::string_view method = DeviceLocationBridge::method(call);
    if (method == "device-location.reset") {
        reset(call.id);
        return;
    }
    if (method == "device-location.stop") {
        stop(call.id);
        return;
    }
    if (!threaded) {
        bridge.fail(call.id, kNoThreads, "unsupported");
        return;
    }

    if (method == "device-location.current") {
        current(call.id, DeviceLocationBridge::parse(call));
    } else if (method == "device-location.watch") {
        watch(call.id, DeviceLocationBridge::parse(call));
    } else {
        answerPermission(call.id);
    }
}

void LinuxLocation::cancel(std::uint64_t call) {
    forget(call);
}

// Ends what the module left running before a reload, after which the thread stops the client, since nothing wants the location.
void LinuxLocation::reset(std::uint64_t call) {
    std::unique_lock lock(mutex);
    stopWatchLocked();
    failAllLocked("cancelled", "The module that asked for the location loaded again.");
    lock.unlock();
    bridge.succeed(call, nullptr);
}

void LinuxLocation::current(std::uint64_t call, const Json& params) {
    const std::optional<double> timeout = DeviceLocationBridge::readNumber(params, "timeout");
    if (!timeout || *timeout <= 0) {
        bridge.fail(call, "The call \"deviceLocation.current\" needs a \"timeout\" of seconds above 0, which the Lua API of the plugin sends.", "invalidParams");
        return;
    }

    const std::lock_guard lock(mutex);
    if (!readDesktopId(call, params)) {
        return;
    }
    const bool precise = DeviceLocationBridge::readBool(params, "precise").value_or(false);
    requests.push_back({.call = call, .timeout = std::chrono::duration<double>(*timeout), .deadline = std::nullopt, .precise = precise});
    wakeLocked();
}

void LinuxLocation::forget(std::uint64_t call) {
    const std::lock_guard lock(mutex);
    std::erase_if(requests, [call](const Request& request) { return request.call == call; });
    wake.notify_one();
}

void LinuxLocation::watch(std::uint64_t call, const Json& params) {
    const std::optional<double> distance = DeviceLocationBridge::readNumber(params, "distance");
    if (!distance || *distance < 0) {
        bridge.fail(call, "The call \"deviceLocation.watch\" needs a \"distance\" of meters, 0 or more, which the Lua API of the plugin sends.", "invalidParams");
        return;
    }

    const std::lock_guard lock(mutex);
    if (!readDesktopId(call, params)) {
        return;
    }
    if (watchAnswering) {
        bridge.fail(watchCall, "A new watch of the location replaced this one before it started.", "cancelled");
    }
    constexpr std::uint32_t kFarthest = std::numeric_limits<std::uint32_t>::max();
    watching = true;
    watchPrecise = DeviceLocationBridge::readBool(params, "precise").value_or(false);
    watchDistance = *distance < static_cast<double>(kFarthest) ? static_cast<std::uint32_t>(*distance) : kFarthest;

    if (started) {
        bridge.succeed(call, nullptr);
        watchAnswering = false;
    } else {
        watchCall = call;
        watchAnswering = true;
    }
    wakeLocked();
}

void LinuxLocation::stop(std::uint64_t call) {
    std::unique_lock lock(mutex);
    stopWatchLocked();
    lock.unlock();
    bridge.succeed(call, nullptr);
}

// Tells whether GeoClue runs on the system bus, or starts there when asked, on a thread of its own so the frame thread never waits for the bus.
void LinuxLocation::answerPermission(std::uint64_t call) {
    std::erase_if(checks, [](const std::future<void>& check) { return check.wait_for(std::chrono::seconds::zero()) == std::future_status::ready; });
    try {
        // clang-format off
        checks.push_back(std::async(std::launch::async, [this, call] {
            const std::optional<std::string_view> missing = GeoClueSession::findMissing(stopping);
            if (missing) {
                bridge.fail(call, *missing, "unsupported");
                return;
            }
            bridge.succeed(call, "unknown");
        }));
        // clang-format on
    } catch (const std::system_error&) {
        bridge.fail(call, "The plugin got no thread to ask the system bus on.", "locationUnknown");
    }
}

void LinuxLocation::run() {
    GeoClueSession session(stopping);
    std::uint32_t appliedDistance = 0;
    const std::function<bool()> isWanted = [this] { return isStillWanted(); };

    for (;;) {
        std::unique_lock lock(mutex);
        wake.wait(lock, [this, &session] { return stopping || isWantedLocked() || session.isOpen(); });
        const bool ending = stopping;
        const bool wanted = isWantedLocked();
        const std::uint32_t distance = watching ? watchDistance : 0;
        const std::string desktop = desktopId;
        lock.unlock();

        if (ending || !wanted) {
            session.end();
            markStopped();
            if (ending) {
                return;
            }
            continue;
        }

        if (!session.isOpen()) {
            const std::optional<GeoClueSession::Failure> failure = session.begin(desktop, distance, isWanted);
            if (failure) {
                if (failure->code != "cancelled") {
                    failAll(failure->code, failure->message);
                }
                continue;
            }
            appliedDistance = distance;
            markStarted();
        }
        if (distance != appliedDistance && session.setDistance(distance)) {
            appliedDistance = distance;
        }

        const std::optional<GeoClueSession::Place> place = session.takePlace();
        if (place) {
            deliver(place->value, place->updated);
        }
        expire();

        const bool connected = session.dispatch();
        if (session.isRevoked()) {
            session.end();
            failAll("denied", "");
        } else if (!connected || session.hasVanished()) {
            session.end();
            failAll("locationUnknown", "The location is unknown: GeoClue, the location service of Linux, left the system bus.");
        }
    }
}

void LinuxLocation::wakeLocked() {
    if (!worker.joinable()) {
        try {
            worker = std::thread(&LinuxLocation::run, this);
        } catch (const std::system_error&) {
            failAllLocked("locationUnknown", "The location is unknown: the plugin got no thread to talk to GeoClue on.");
            return;
        }
    }
    wake.notify_one();
}

bool LinuxLocation::readDesktopId(std::uint64_t call, const Json& params) {
    std::optional<std::string> given = DeviceLocationBridge::readText(params, "desktopId");
    if (!given || given->empty()) {
        bridge.fail(call, "GeoClue knows an app by its desktop id, which the Lua API of the plugin sends as \"desktopId\", and this call came without it.", "invalidParams");
        return false;
    }
    desktopId = std::move(*given);
    return true;
}

bool LinuxLocation::isWantedLocked() const {
    return !requests.empty() || watching;
}

bool LinuxLocation::isStillWanted() {
    const std::lock_guard lock(mutex);
    return !stopping && isWantedLocked();
}

// The client started, so a watch that waited for it answers.
void LinuxLocation::markStarted() {
    const std::lock_guard lock(mutex);
    started = true;
    if (watchAnswering) {
        bridge.succeed(watchCall, nullptr);
        watchAnswering = false;
    }
}

void LinuxLocation::markStopped() {
    const std::lock_guard lock(mutex);
    started = false;
}

void LinuxLocation::deliver(const Json& place, bool updated) {
    const std::lock_guard lock(mutex);
    for (const Request& request : requests) {
        bridge.succeed(request.call, place);
    }
    requests.clear();

    if (updated && watching) {
        bridge.emit("device-location.changed", place, DeviceLocationBridge::Delivery::Batched);
    }
}

void LinuxLocation::expire() {
    const Clock::time_point now = Clock::now();
    const std::lock_guard lock(mutex);
    std::vector<Request> kept;
    for (Request& request : requests) {
        if (!request.deadline) {
            request.deadline = now + std::chrono::duration_cast<Clock::duration>(request.timeout);
        }
        if (now < *request.deadline) {
            kept.push_back(request);
            continue;
        }
        bridge.fail(request.call, "No fix of the location came within " + DeviceLocationBridge::seconds(request.timeout.count()) + " seconds.", "timeout");
    }
    requests = std::move(kept);
}

void LinuxLocation::failAll(std::string_view code, std::string_view message) {
    const std::lock_guard lock(mutex);
    started = false;
    failAllLocked(code, message);
}

void LinuxLocation::failAllLocked(std::string_view code, std::string_view message) {
    const bool denied = code == "denied";
    for (const Request& request : requests) {
        const std::string reason = denied ? DeviceLocationBridge::refusal(request.precise ? "preciseLocation" : "location") : std::string(message);
        bridge.fail(request.call, reason, code);
    }
    requests.clear();

    if (!watching) {
        return;
    }
    const std::string reason = denied ? DeviceLocationBridge::refusal(watchPrecise ? "preciseLocation" : "location") : std::string(message);
    if (watchAnswering) {
        bridge.fail(watchCall, reason, code);
    } else {
        bridge.emit("device-location.stopped", DeviceLocationBridge::failure(reason, code));
    }
    watching = false;
    watchAnswering = false;
}

void LinuxLocation::stopWatchLocked() {
    if (watchAnswering) {
        bridge.fail(watchCall, "The watch of the location stopped before it started.", "cancelled");
    }
    watching = false;
    watchAnswering = false;
    wake.notify_one();
}

} // namespace device_location_plugin
