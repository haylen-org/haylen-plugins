#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

struct MYSOFA_HRTF;

namespace audio_sofa_plugin {

// The responses of the ears of a head that a SOFA file holds, resampled to the rate of the mixer and laid out as a file of the `.hrtf` format of the engine, which the mixer takes as it is.
class HrtfSet final {
  public:
    // Reads the bytes of a SOFA file of the convention `SimpleFreeFieldHRIR` and resamples its responses to the rate. Throws std::runtime_error with a sentence that names the file when the bytes hold no such set, and std::bad_alloc when memory runs out.
    [[nodiscard]] static HrtfSet read(std::string_view path, std::span<const char> bytes, std::uint32_t sampleRate);

    [[nodiscard]] std::uint32_t getSampleRate() const noexcept {
        return sampleRate;
    }
    [[nodiscard]] std::uint32_t getLength() const noexcept {
        return length;
    }
    [[nodiscard]] std::uint32_t getDirectionCount() const noexcept {
        return directionCount;
    }
    [[nodiscard]] std::span<const std::byte> getFile() const noexcept {
        return file;
    }

  private:
    // The magic and the version that open a file of the `.hrtf` format.
    static constexpr std::uint32_t kMagic = 0x46545248U;
    static constexpr std::uint32_t kVersion = 1;
    static constexpr std::uint32_t kEars = 2;

    // The sample rates of the responses that the plugin resamples, in hertz.
    static constexpr float kMinRate = 8000.0F;
    static constexpr float kMaxRate = 384000.0F;

    // The samples of the responses of both ears that a set holds at most, twice the largest set of the engine, so a small file that claims a huge set never takes the memory of the device.
    static constexpr std::uint64_t kMaxSamples = 128ULL * 1024ULL * 1024ULL;

    // Frees a set of libmysofa once the reading ends.
    struct Loaded {
        MYSOFA_HRTF* hrtf = nullptr;

        explicit Loaded(MYSOFA_HRTF* value) noexcept : hrtf(value) {}
        Loaded(const Loaded&) = delete;
        Loaded& operator=(const Loaded&) = delete;
        ~Loaded();
    };

    [[noreturn]] static void throwDamaged(std::string_view path);
    static void checkConvention(MYSOFA_HRTF& hrtf, std::string_view path);
    static void checkArrays(const MYSOFA_HRTF& hrtf, std::string_view path);
    static void resample(MYSOFA_HRTF& hrtf, std::uint32_t rate, std::string_view path);
    static void checkSize(std::uint64_t directions, std::uint64_t samples, std::string_view path);
    [[nodiscard]] static float toAzimuth(float degrees) noexcept;
    [[nodiscard]] static std::uint32_t getDelay(const MYSOFA_HRTF& hrtf, std::uint32_t measurement, std::uint32_t ear, std::string_view path);
    void write(const MYSOFA_HRTF& hrtf, std::string_view path);
    void put(std::uint32_t value);
    void put(float value);

    std::uint32_t sampleRate = 0;
    std::uint32_t length = 0;
    std::uint32_t directionCount = 0;
    std::vector<std::byte> file;
};

} // namespace audio_sofa_plugin
