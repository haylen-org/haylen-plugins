// The motion sensors of Windows: the accelerometer, the gyrometer and the relative orientation sensor of tablets and convertibles through `Windows.Devices.Sensors`, called with C++/WinRT, whose headers come with the Windows SDK. Windows gates none of them behind a permission for desktop apps, so the permission `motion` tells whether the computer has one of them. A thread of the library alone starts and stops the sensors, which deliver their readings on threads of Windows in the axes of the device in its native orientation, with the quarter turns of the display that shows the app.

#define NOMINMAX
#include <windows.h>

#include <roapi.h>
#include <wrl/wrappers/corewrappers.h>

#include <winrt/Windows.Devices.Sensors.h>
#include <winrt/Windows.Foundation.h>

#include "MotionDevice.hpp"

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <numbers>
#include <optional>
#include <string_view>
#include <thread>
#include <utility>

namespace motion_sensors_plugin {

using winrt::Windows::Devices::Sensors::Accelerometer;
using winrt::Windows::Devices::Sensors::AccelerometerReadingChangedEventArgs;
using winrt::Windows::Devices::Sensors::Gyrometer;
using winrt::Windows::Devices::Sensors::GyrometerReadingChangedEventArgs;
using winrt::Windows::Devices::Sensors::OrientationSensor;
using winrt::Windows::Devices::Sensors::OrientationSensorReadingChangedEventArgs;
using winrt::Windows::Devices::Sensors::SensorReadingType;

struct MotionDevice::System {
    // A thread of the library that runs its jobs in order, in the multithreaded apartment, where the sensors of the Windows Runtime open.
    class Worker final {
      public:
        Worker() : thread(&Worker::run, this) {}

        void post(std::function<void()> job) {
            {
                const std::lock_guard<std::mutex> guard(mutex);
                jobs.push_back(std::move(job));
            }
            wake.notify_one();
        }

        // Drops the jobs that wait, runs `last` after the job that runs and waits for the end of the thread.
        void end(std::function<void()> last) {
            {
                const std::lock_guard<std::mutex> guard(mutex);
                jobs.clear();
                jobs.push_back(std::move(last));
                ended = true;
            }
            wake.notify_one();
            thread.join();
        }

      private:
        void run() {
            const Microsoft::WRL::Wrappers::RoInitializeWrapper apartment(RO_INIT_MULTITHREADED);
            for (;;) {
                std::function<void()> job;
                {
                    std::unique_lock<std::mutex> guard(mutex);
                    wake.wait(guard, [this] { return ended || !jobs.empty(); });
                    if (jobs.empty()) {
                        return;
                    }
                    job = std::move(jobs.front());
                    jobs.pop_front();
                }
                job();
            }
        }

        std::mutex mutex;
        std::condition_variable wake;
        std::deque<std::function<void()>> jobs;
        bool ended = false;
        std::thread thread;
    };

    // The sensors of the computer, which Windows gives as their defaults, or as null where the computer lacks one.
    struct Sensors {
        Accelerometer accelerometer{nullptr};
        Gyrometer gyroscope{nullptr};
        OrientationSensor attitude{nullptr};

        static Sensors find() {
            Sensors sensors;
            sensors.accelerometer = Accelerometer::GetDefault();
            sensors.gyroscope = Gyrometer::GetDefault();
            sensors.attitude = OrientationSensor::GetDefault(SensorReadingType::Relative);
            return sensors;
        }

        [[nodiscard]] bool has(std::string_view name) const {
            if (name == "accelerometer") {
                return accelerometer != nullptr;
            }
            if (name == "gyroscope") {
                return gyroscope != nullptr;
            }
            if (name == "attitude") {
                return attitude != nullptr;
            }
            return false;
        }

        [[nodiscard]] bool empty() const {
            return accelerometer == nullptr && gyroscope == nullptr && attitude == nullptr;
        }
    };

    // The way of the readings of one session to the app, which every handler of a sensor holds, since Windows may still deliver a reading while the sensors stop.
    struct Feed {
        // A desktop app is in the background while its window is minimized, and the plugin sends no readings then.
        void send(std::string_view sensor, double x, double y, double z, std::optional<double> w) const {
            const auto handle = reinterpret_cast<HWND>(static_cast<std::uintptr_t>(window));
            if (window != 0 && IsIconic(handle)) {
                return;
            }

            MotionSensorsBridge::Json reading = {{"session", session}, {"sensor", sensor}, {"x", x}, {"y", y}, {"z", z}};
            if (w) {
                reading["w"] = *w;
            }
            reading["turns"] = turns();
            bridge.emit("motion-sensors.reading", reading);
        }

        // The quarter turns counterclockwise of the device while its display keeps the app upright. Windows tells how far the image of the display turns counterclockwise from the native orientation of the panel, which is the opposite turn of the device.
        [[nodiscard]] int turns() const {
            if (window == 0) {
                return 0;
            }
            MONITORINFOEXW monitor{};
            monitor.cbSize = sizeof(monitor);
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            const HMONITOR display = MonitorFromWindow(reinterpret_cast<HWND>(static_cast<std::uintptr_t>(window)), MONITOR_DEFAULTTONEAREST);
            if (!GetMonitorInfoW(display, &monitor) || !EnumDisplaySettingsExW(monitor.szDevice, ENUM_CURRENT_SETTINGS, &mode, 0)) {
                return 0;
            }
            return static_cast<int>((4 - mode.dmDisplayOrientation % 4) % 4);
        }

        MotionSensorsBridge bridge;
        std::int64_t session = 0;
        std::uint64_t window = 0;
    };

    // The sensors that run for a session, whose readings reach the app while their revokers live.
    struct Run {
        Sensors sensors;
        Accelerometer::ReadingChanged_revoker accelerations;
        Gyrometer::ReadingChanged_revoker rotations;
        OrientationSensor::ReadingChanged_revoker attitudes;
    };

    // The acceleration of gravity in meters per second squared, since Windows measures accelerations in units of it.
    static constexpr double kGravity = 9.80665;
    static constexpr double kRadiansPerDegree = std::numbers::pi / 180;

    // The words of a list of sensor names, such as "accelerometer" and "gyroscope".
    static std::string listNames(const std::vector<std::string>& names) {
        std::string text;
        for (std::size_t index = 0; index < names.size(); ++index) {
            if (index > 0) {
                text += index + 1 == names.size() ? " and " : ", ";
            }
            text += "\"" + names[index] + "\"";
        }
        return text;
    }

    void start(std::uint64_t call, std::int64_t started, double rate, const std::vector<std::string>& names, std::uint64_t window) {
        const Sensors sensors = Sensors::find();
        std::vector<std::string> absent;
        for (const std::string& name : names) {
            if (!sensors.has(name)) {
                absent.push_back(name);
            }
        }
        if (sensors.empty()) {
            bridge.fail(call, "This computer has no motion sensors.", "unsupported");
            return;
        }
        if (!absent.empty()) {
            const std::string_view noun = absent.size() == 1 ? "sensor " : "sensors ";
            bridge.fail(call, "The computer has no motion " + std::string(noun) + listNames(absent) + ".", "unsupported");
            return;
        }
        if (watched != started) {
            bridge.fail(call, "The app stopped the motion sensors before they started.", "cancelled");
            return;
        }

        stopSensors();
        Run& running = current.emplace();
        const auto feed = std::make_shared<const Feed>(Feed{.bridge = bridge, .session = started, .window = window});
        const auto interval = static_cast<std::uint32_t>(std::lround(1000.0 / rate));
        for (const std::string& name : names) {
            open(running, sensors, name, interval, feed);
        }
        bridge.succeed(call, {{"sensors", names}});
    }

    // Starts one sensor at the interval that the rate asks for, kept within what the sensor delivers. Windows measures the acceleration of gravity as the pull toward the ground, so the readings turn around into the push that holds the device up, as the other platforms measure it, and the rotation turns from degrees into radians.
    static void open(Run& running, const Sensors& sensors, const std::string& name, std::uint32_t interval, const std::shared_ptr<const Feed>& feed) {
        if (name == "accelerometer") {
            running.sensors.accelerometer = sensors.accelerometer;
            sensors.accelerometer.ReportInterval(std::max(interval, sensors.accelerometer.MinimumReportInterval()));
            // clang-format off
            running.accelerations = sensors.accelerometer.ReadingChanged(winrt::auto_revoke, [feed](const Accelerometer&, const AccelerometerReadingChangedEventArgs& args) {
                const auto reading = args.Reading();
                feed->send("accelerometer", -reading.AccelerationX() * kGravity, -reading.AccelerationY() * kGravity, -reading.AccelerationZ() * kGravity, std::nullopt);
            });
            // clang-format on
            return;
        }
        if (name == "gyroscope") {
            running.sensors.gyroscope = sensors.gyroscope;
            sensors.gyroscope.ReportInterval(std::max(interval, sensors.gyroscope.MinimumReportInterval()));
            // clang-format off
            running.rotations = sensors.gyroscope.ReadingChanged(winrt::auto_revoke, [feed](const Gyrometer&, const GyrometerReadingChangedEventArgs& args) {
                const auto reading = args.Reading();
                feed->send("gyroscope", reading.AngularVelocityX() * kRadiansPerDegree, reading.AngularVelocityY() * kRadiansPerDegree, reading.AngularVelocityZ() * kRadiansPerDegree, std::nullopt);
            });
            // clang-format on
            return;
        }
        running.sensors.attitude = sensors.attitude;
        sensors.attitude.ReportInterval(std::max(interval, sensors.attitude.MinimumReportInterval()));
        // clang-format off
        running.attitudes = sensors.attitude.ReadingChanged(winrt::auto_revoke, [feed](const OrientationSensor&, const OrientationSensorReadingChangedEventArgs& args) {
            const auto quaternion = args.Reading().Quaternion();
            feed->send("attitude", quaternion.X(), quaternion.Y(), quaternion.Z(), quaternion.W());
        });
        // clang-format on
    }

    // Stops every sensor, after which Windows sends no reading, and restores the interval that each one had by default.
    void stopSensors() {
        if (!current) {
            return;
        }
        Run& running = *current;
        running.accelerations.revoke();
        running.rotations.revoke();
        running.attitudes.revoke();
        restoreInterval(running.sensors.accelerometer);
        restoreInterval(running.sensors.gyroscope);
        restoreInterval(running.sensors.attitude);
        current.reset();
    }

    // Windows refuses the interval of a sensor that left the computer, which has none to restore.
    template <typename Sensor> static void restoreInterval(const Sensor& sensor) {
        try {
            if (sensor) {
                sensor.ReportInterval(0);
            }
        } catch (const winrt::hresult_error&) {
            return;
        }
    }

    MotionSensorsBridge bridge;
    // Only the worker touches the sessions and the sensors.
    Worker worker;
    std::int64_t watched = 0;
    std::uint64_t watch = 0;
    std::optional<Run> current;
};

MotionDevice::MotionDevice(MotionSensorsBridge bridge) : system(new System{.bridge = std::move(bridge)}) {}

MotionDevice::~MotionDevice() {
    system->worker.end([sensors = system.get()] { sensors->stopSensors(); });
}

// Answers the permission `motion`, which Windows grants every desktop app on a computer with a motion sensor and asks no one for.
void MotionDevice::permission(std::uint64_t call) {
    System* sensors = system.get();
    // clang-format off
    sensors->worker.post([sensors, call] {
        try {
            if (System::Sensors::find().empty()) {
                sensors->bridge.fail(call, "This computer has no motion sensors.", "unsupported");
                return;
            }
            sensors->bridge.succeed(call, "granted");
        } catch (const winrt::hresult_error& error) {
            sensors->bridge.fail(call, "Windows did not tell its motion sensors: " + winrt::to_string(error.message()), "failed");
        }
    });
    // clang-format on
}

// Holds the call while the sensors of the session run, until the app gives it up.
void MotionDevice::watch(std::uint64_t call, std::int64_t session) {
    System* sensors = system.get();
    // clang-format off
    sensors->worker.post([sensors, call, session] {
        sensors->stopSensors();
        sensors->watched = session;
        sensors->watch = call;
    });
    // clang-format on
}

void MotionDevice::cancelWatch(std::uint64_t call) {
    System* sensors = system.get();
    // clang-format off
    sensors->worker.post([sensors, call] {
        if (sensors->watch != call) {
            return;
        }
        sensors->stopSensors();
        sensors->watched = 0;
        sensors->watch = 0;
    });
    // clang-format on
}

void MotionDevice::start(std::uint64_t call, std::int64_t session, double rate, std::vector<std::string> sensors, std::uint64_t window) {
    System* device = system.get();
    // clang-format off
    device->worker.post([device, call, session, rate, window, names = std::move(sensors)] {
        try {
            device->start(call, session, rate, names, window);
        } catch (const winrt::hresult_error& error) {
            device->stopSensors();
            device->bridge.fail(call, "Windows did not start the motion sensors: " + winrt::to_string(error.message()), "failed");
        }
    });
    // clang-format on
}

} // namespace motion_sensors_plugin
