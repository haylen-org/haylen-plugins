#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

struct MYSOFA_HRTF;

namespace sofa {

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

    // Frees a set of libmysofa once the reading ends.
    struct Loaded {
        MYSOFA_HRTF* hrtf = nullptr;

        explicit Loaded(MYSOFA_HRTF* value) noexcept : hrtf(value) {}
        Loaded(const Loaded&) = delete;
        Loaded& operator=(const Loaded&) = delete;
        ~Loaded();
    };

    [[nodiscard]] static std::string_view describe(int error) noexcept;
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

} // namespace sofa
