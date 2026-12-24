#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <future>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "DeviceLocationBridge.hpp"

namespace device_location_plugin {

// The desktop half of the Device Location plugin on Linux, in the desktop player and the Linux app: the location of GeoClue, the location service of Linux, over the system bus of D-Bus, and the handlers of the permissions `location`, `preciseLocation` and `backgroundLocation`. GeoClue asks the person through its agent when a client of the app starts and tells nothing before, so the permissions answer `unknown`, and the agent knows the app by its desktop id, the identifier of the app that the Lua API sends. A desktop app reads the location in the background as it does in use. The handlers run on the frame thread, and a thread of the plugin talks to GeoClue.
class LinuxLocation final {
  public:
    static constexpr const auto& kMethods = DeviceLocationBridge::kMethods;

    explicit LinuxLocation(DeviceLocationBridge value);
    // Ends the watch and the calls that wait without an answer, and waits for the threads, which leave every wait for a service of the system bus within a moment.
    ~LinuxLocation();
    LinuxLocation(const LinuxLocation&) = delete;
    LinuxLocation& operator=(const LinuxLocation&) = delete;

    void handle(const HaylenPlatformNativeCallsCall& call);
    // The app gave a call of `current` up, so it stops waiting without an answer.
    void cancel(std::uint64_t call);

  private:
    using Json = DeviceLocationBridge::Json;
    using Clock = std::chrono::steady_clock;

    // A call of `current` that waits for a fix: its deadline counts from the moment GeoClue started the client, after the agent let the app read the location.
    struct Request {
        std::uint64_t call;
        std::chrono::duration<double> timeout;
        std::optional<Clock::time_point> deadline;
        bool precise;
    };

    static constexpr std::string_view kNoThreads = "The D-Bus library of this system cannot serve threads, which the thread of GeoClue needs.";

    void reset(std::uint64_t call);
    void current(std::uint64_t call, const Json& params);
    void forget(std::uint64_t call);
    void watch(std::uint64_t call, const Json& params);
    void stop(std::uint64_t call);
    void answerPermission(std::uint64_t call);

    // The thread of GeoClue: it starts the client while the app wants the location, serves its updates and deadlines, stops it once nothing wants it, and ends with the plugin.
    void run();
    // Starts the thread of GeoClue where it does not run, and wakes it for what the frame thread asked, under the lock.
    void wakeLocked();
    // Reads the desktop id that GeoClue knows the app by, under the lock, and fails the call without it.
    [[nodiscard]] bool readDesktopId(std::uint64_t call, const Json& params);
    [[nodiscard]] bool isWantedLocked() const;
    [[nodiscard]] bool isStillWanted();
    void markStarted();
    void markStopped();
    // Answers every waiting call with the place, and sends a new place to the watch as a batched event.
    void deliver(const Json& place, bool updated);
    // Starts the deadlines of the calls that waited for the client, and fails the calls whose deadline passed.
    void expire();
    // Fails every waiting call and ends the watch with the same reason, where a refusal names the permission of each call.
    void failAll(std::string_view code, std::string_view message);
    void failAllLocked(std::string_view code, std::string_view message);
    void stopWatchLocked();

    DeviceLocationBridge bridge;
    std::atomic<bool> stopping = false;
    std::mutex mutex;
    std::condition_variable wake;
    std::vector<Request> requests;
    std::string desktopId;
    std::uint64_t watchCall = 0;
    std::uint32_t watchDistance = 0;
    bool watching = false;
    bool watchPrecise = false;
    bool watchAnswering = false;
    bool threaded = false;
    bool started = false;
    std::thread worker;
    // The questions about GeoClue that wait for the system bus, each on a thread of its own.
    std::vector<std::future<void>> checks;
};

} // namespace device_location_plugin
