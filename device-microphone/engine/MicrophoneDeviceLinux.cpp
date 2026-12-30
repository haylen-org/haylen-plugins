// The microphone of Linux: the default capture device of ALSA as mono floats, whose plug layer converts the samples of the device to the rate the app asks for. Linux gates no microphone for an app outside a sandbox, so the permission `microphone` is granted and a request shows no prompt. A thread of the recording reads the samples.

#include "MicrophoneDevice.hpp"

#include <atomic>
#include <cerrno>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "AlsaLibrary.hpp"

namespace device_microphone_plugin {

struct MicrophoneDevice::System {
    // The recording of the default capture device, whose blocks of a hundredth of a second its thread reads and pushes into the stream. The frame thread starts and stops it, and the thread reads only what never changes while it runs, besides the flag that stops it.
    class Recording final {
      public:
        struct Opened {
            std::unique_ptr<Recording> recording;
            std::string message;
            std::string code = "microphoneFailed";
            DeviceMicrophoneBridge::Json data = nullptr;
        };

        // Opens the default capture device for mono floats at the rate, or returns the reason it does not. A system without ALSA or without a capture device answers `unsupported`.
        static Opened open(const DeviceMicrophoneBridge& bridge, int sampleRate) {
            const std::shared_ptr<const AlsaLibrary> alsa = std::make_shared<const AlsaLibrary>();
            if (!alsa->getMissing().empty()) {
                return {.recording = nullptr, .message = "The microphone records through ALSA, and this system lacks \"" + alsa->getMissing().front() + "\". Install the package of ALSA of the distribution.", .code = "unsupported", .data = {{"missing", alsa->getMissing()}}};
            }

            AlsaLibrary::Pcm* opened = nullptr;
            const int status = alsa->open(&opened, "default", AlsaLibrary::kCapture, AlsaLibrary::kNonBlocking);
            if (status < 0) {
                const bool absent = status == -ENOENT || status == -ENODEV || status == -ENXIO;
                const std::string reason = alsa->describe(status);
                if (absent) {
                    return {.recording = nullptr, .message = "This device has no microphone that ALSA opens: " + reason + ".", .code = "unsupported"};
                }
                return {.recording = nullptr, .message = "The microphone did not open: " + reason + "."};
            }
            Device device(opened, alsa->close);

            const int configured = alsa->configure(device.get(), AlsaLibrary::kFloatLittleEndian, AlsaLibrary::kInterleavedReads, 1, static_cast<unsigned>(sampleRate), 1, kLatencyMicroseconds);
            if (configured < 0) {
                return {.recording = nullptr, .message = "The microphone refused mono samples at " + std::to_string(sampleRate) + " Hz: " + alsa->describe(configured) + "."};
            }

            const std::string name = "microphone-" + std::to_string(sampleRate);
            const HaylenObject stream = bridge.openStream(name, sampleRate);
            if (stream.table == nullptr) {
                return {.recording = nullptr, .message = "The microphone did not start: the audio stream did not open."};
            }
            const int started = alsa->start(device.get());
            if (started < 0) {
                return {.recording = nullptr, .message = "The microphone did not start: " + std::string(alsa->describe(started)) + "."};
            }
            return {.recording = std::unique_ptr<Recording>(new Recording(bridge, alsa, std::move(device), stream, sampleRate)), .message = ""};
        }

        ~Recording() {
            running.store(false);
            reader.join();
        }

        Recording(const Recording&) = delete;
        Recording& operator=(const Recording&) = delete;

        [[nodiscard]] int getSampleRate() const {
            return sampleRate;
        }

      private:
        using Device = std::unique_ptr<AlsaLibrary::Pcm, int (*)(AlsaLibrary::Pcm*)>;

        static constexpr unsigned kLatencyMicroseconds = 100000;
        static constexpr int kWaitMilliseconds = 100;

        Recording(const DeviceMicrophoneBridge& owner, std::shared_ptr<const AlsaLibrary> library, Device opened, HaylenObject audioStream, int rate) : bridge(owner), alsa(std::move(library)), device(std::move(opened)), stream(audioStream), sampleRate(rate), block(static_cast<std::size_t>(rate / 100)), reader(&Recording::read, this) {}

        // Reads every block that the device captured and pushes it, until the frame thread stops the recording or the device fails for good. An overrun, when the thread fell behind, starts the device again.
        void read() {
            while (running.load()) {
                const int waited = alsa->wait(device.get(), kWaitMilliseconds);
                if (waited == 0) {
                    continue;
                }

                const long frames = waited < 0 ? waited : alsa->read(device.get(), block.data(), block.size());
                if (frames == -EAGAIN) {
                    continue;
                }
                if (frames >= 0) {
                    DeviceMicrophoneBridge::push(stream, block.data(), static_cast<std::size_t>(frames));
                    continue;
                }

                int recovered = alsa->recover(device.get(), static_cast<int>(frames), 1);
                if (recovered == 0) {
                    recovered = alsa->start(device.get());
                }
                if (recovered < 0) {
                    bridge.emit("device-microphone.stopped", {{"message", "The microphone stopped: " + std::string(alsa->describe(recovered)) + "."}, {"code", "microphoneFailed"}});
                    return;
                }
            }
        }

        DeviceMicrophoneBridge bridge;
        std::shared_ptr<const AlsaLibrary> alsa;
        Device device;
        HaylenObject stream;
        const int sampleRate;
        std::vector<float> block;
        std::atomic<bool> running{true};
        std::thread reader;
    };

    DeviceMicrophoneBridge bridge;
    std::unique_ptr<Recording> recording;
};

MicrophoneDevice::MicrophoneDevice(DeviceMicrophoneBridge bridge) : system(std::make_shared<System>(System{.bridge = std::move(bridge), .recording = nullptr})) {}

MicrophoneDevice::~MicrophoneDevice() = default;

void MicrophoneDevice::start(std::uint64_t call, int sampleRate) {
    system->recording.reset();
    System::Recording::Opened opened = System::Recording::open(system->bridge, sampleRate);
    if (!opened.recording) {
        system->bridge.fail(call, opened.message, opened.code, opened.data);
        return;
    }

    system->recording = std::move(opened.recording);
    const int rate = system->recording->getSampleRate();
    system->bridge.succeed(call, {{"sampleRate", rate}, {"channels", 1}, {"stream", "microphone-" + std::to_string(rate)}});
}

void MicrophoneDevice::stop(std::uint64_t call) {
    system->recording.reset();
    system->bridge.succeed(call, nullptr);
}

void MicrophoneDevice::permission(std::uint64_t call) {
    system->bridge.succeed(call, "granted");
}

void MicrophoneDevice::requestPermission(std::uint64_t call) {
    system->bridge.succeed(call, "granted");
}

} // namespace device_microphone_plugin
