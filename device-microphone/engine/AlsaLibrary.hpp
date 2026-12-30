#pragma once

#include <string>
#include <vector>

namespace device_microphone_plugin {

// The functions of ALSA that a recording calls, in the C interface that its library keeps, which load while the app runs. So an app builds without the headers of ALSA and starts on a system without the library.
class AlsaLibrary final {
  public:
    // The device of ALSA, which only the library looks into.
    struct Pcm;

    static constexpr int kCapture = 1;
    static constexpr int kNonBlocking = 1;
    static constexpr int kFloatLittleEndian = 14;
    static constexpr int kInterleavedReads = 3;

    // Loads the functions, all of them unless `getMissing` names what the system lacks.
    AlsaLibrary();

    [[nodiscard]] const std::vector<std::string>& getMissing() const noexcept {
        return missing;
    }

    int (*open)(Pcm** device, const char* name, int stream, int mode) = nullptr;
    int (*close)(Pcm* device) = nullptr;
    int (*configure)(Pcm* device, int format, int access, unsigned channels, unsigned sampleRate, int resamples, unsigned latency) = nullptr;
    int (*start)(Pcm* device) = nullptr;
    int (*wait)(Pcm* device, int milliseconds) = nullptr;
    long (*read)(Pcm* device, void* frames, unsigned long count) = nullptr;
    int (*recover)(Pcm* device, int error, int silent) = nullptr;
    const char* (*describe)(int error) = nullptr;

  private:
    std::vector<std::string> missing;
};

} // namespace device_microphone_plugin
