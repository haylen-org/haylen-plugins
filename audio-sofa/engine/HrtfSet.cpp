#include "HrtfSet.hpp"

#include <algorithm>
#include <bit>
#include <cerrno>
#include <cmath>
#include <format>
#include <limits>
#include <new>
#include <numbers>
#include <stdexcept>
#include <string>

#include <mysofa.h>

namespace audio_sofa_plugin {

HrtfSet::Loaded::~Loaded() {
    mysofa_free(hrtf);
}

// The engine places the left ear first, as a SOFA file of the convention `SimpleFreeFieldHRIR` does.
HrtfSet HrtfSet::read(std::string_view path, std::span<const char> bytes, std::uint32_t rate) {
    int error = MYSOFA_OK;
    const Loaded loaded(mysofa_load_data(bytes.data(), bytes.size(), &error));
    if (error == MYSOFA_NO_MEMORY || error == ENOMEM) {
        throw std::bad_alloc();
    }

    if (loaded.hrtf == nullptr || error != MYSOFA_OK) {
        throwDamaged(path);
    }

    MYSOFA_HRTF& hrtf = *loaded.hrtf;
    checkConvention(hrtf, path);
    checkArrays(hrtf, path);
    mysofa_tospherical(&hrtf);
    resample(hrtf, rate, path);

    HrtfSet set;
    set.sampleRate = rate;
    set.write(hrtf, path);
    return set;
}

void HrtfSet::throwDamaged(std::string_view path) {
    throw std::runtime_error(std::format("The file \"{}\" is no SOFA file or is damaged. Save it again as a SOFA file of the convention \"SimpleFreeFieldHRIR\".", path));
}

// The library checks the attributes of the convention before the dimensions, so a file with another count of receivers is one of the convention.
void HrtfSet::checkConvention(MYSOFA_HRTF& hrtf, std::string_view path) {
    const int error = mysofa_check(&hrtf);
    if (error == MYSOFA_INVALID_DIMENSIONS && hrtf.R != kEars) {
        throw std::runtime_error(std::format("The file \"{}\" holds {} receivers, and a set of the responses of a head holds two, the left ear and then the right one.", path, hrtf.R));
    }

    if (error != MYSOFA_OK) {
        throw std::runtime_error(std::format("The file \"{}\" holds no set of head responses that the plugin reads. Save it as a SOFA file of the convention \"SimpleFreeFieldHRIR\", with the impulse responses of the two ears for each direction.", path));
    }
}

// The library reads the dimensions and the values of a file apart, so the counts of the values are checked against the dimensions before anything reads them.
void HrtfSet::checkArrays(const MYSOFA_HRTF& hrtf, std::string_view path) {
    const std::uint64_t directions = hrtf.M;
    const bool positioned = hrtf.SourcePosition.values != nullptr && hrtf.SourcePosition.elements == directions * hrtf.C;
    if (!positioned || hrtf.DataSamplingRate.values == nullptr || hrtf.DataSamplingRate.elements != 1) {
        throwDamaged(path);
    }

    const bool responding = hrtf.N > 0 && hrtf.DataIR.values != nullptr && hrtf.DataIR.elements == directions * kEars * hrtf.N;
    if (!responding) {
        throwDamaged(path);
    }
}

// Every response takes the rate of the mixer, and the size of the set is checked before the library makes room for the longer responses.
void HrtfSet::resample(MYSOFA_HRTF& hrtf, std::uint32_t rate, std::string_view path) {
    const float fileRate = hrtf.DataSamplingRate.values[0];
    if (fileRate == static_cast<float>(rate)) {
        return;
    }

    const bool reachable = fileRate >= kMinRate && fileRate <= kMaxRate;
    int error = MYSOFA_INVALID_FORMAT;
    if (reachable) {
        const double resampled = std::ceil(static_cast<double>(hrtf.N) * rate / fileRate);
        checkSize(hrtf.M, static_cast<std::uint64_t>(resampled), path);
        error = mysofa_resample(&hrtf, static_cast<float>(rate));
    }

    if (error == MYSOFA_NO_MEMORY) {
        throw std::bad_alloc();
    }

    if (error != MYSOFA_OK) {
        throw std::runtime_error(std::format("The responses of the file \"{}\" cannot be resampled to the {} hertz of the audio. Save the file at that rate.", path, rate));
    }
}

void HrtfSet::checkSize(std::uint64_t directions, std::uint64_t samples, std::string_view path) {
    if (samples > kMaxSamples / kEars / directions) {
        throw std::runtime_error(std::format("The file \"{}\" holds {} directions with {} samples for each ear at the rate of the audio, more than a set of head responses can hold. Save it with fewer directions or shorter responses.", path, directions, samples));
    }
}

// SOFA measures the azimuth in degrees counterclockwise from the front, and the engine in radians toward the right, between minus pi and pi.
float HrtfSet::toAzimuth(float degrees) noexcept {
    const float right = -degrees * std::numbers::pi_v<float> / 180.0F;
    return std::remainder(right, 2.0F * std::numbers::pi_v<float>);
}

// A file keeps one delay for each ear of every measurement, or one for each ear that every measurement shares, in samples of the rate of the responses.
std::uint32_t HrtfSet::getDelay(const MYSOFA_HRTF& hrtf, std::uint32_t measurement, std::uint32_t ear, std::string_view path) {
    const MYSOFA_ARRAY& delays = hrtf.DataDelay;
    const std::size_t index = delays.elements == hrtf.R ? ear : (static_cast<std::size_t>(measurement) * hrtf.R) + ear;
    if (delays.values == nullptr || index >= delays.elements) {
        return 0;
    }

    const float delay = delays.values[index];
    if (!std::isfinite(delay) || delay < 0.0F || delay > static_cast<float>(std::numeric_limits<std::uint16_t>::max())) {
        throw std::runtime_error(std::format("A delay of the responses of the file \"{}\" is no number of samples between 0 and 65535. Save the file with the delays inside its responses.", path));
    }

    return static_cast<std::uint32_t>(std::lround(delay));
}

// The engine plays a response as it is, so the delays of the file move the samples of each ear later, and every response takes the length of the longest.
void HrtfSet::write(const MYSOFA_HRTF& hrtf, std::string_view path) {
    std::uint32_t longest = 0;
    for (std::uint32_t measurement = 0; measurement < hrtf.M; ++measurement) {
        for (std::uint32_t ear = 0; ear < kEars; ++ear) {
            longest = std::max(longest, getDelay(hrtf, measurement, ear, path));
        }
    }

    checkSize(hrtf.M, static_cast<std::uint64_t>(hrtf.N) + longest, path);
    length = hrtf.N + longest;
    directionCount = hrtf.M;
    const std::size_t samples = static_cast<std::size_t>(directionCount) * ((static_cast<std::size_t>(length) * kEars) + 2U);
    file.reserve((5U + samples) * sizeof(float));
    for (const std::uint32_t value : {kMagic, kVersion, sampleRate, length, directionCount}) {
        put(value);
    }

    for (std::uint32_t measurement = 0; measurement < hrtf.M; ++measurement) {
        const float* position = hrtf.SourcePosition.values + (static_cast<std::size_t>(measurement) * hrtf.C);
        put(toAzimuth(position[0]));
        put(position[1] * std::numbers::pi_v<float> / 180.0F);
        for (std::uint32_t ear = 0; ear < kEars; ++ear) {
            const std::uint32_t delay = getDelay(hrtf, measurement, ear, path);
            const float* response = hrtf.DataIR.values + ((static_cast<std::size_t>(measurement) * hrtf.R + ear) * hrtf.N);
            for (std::uint32_t sample = 0; sample < length; ++sample) {
                const bool inside = sample >= delay && sample - delay < hrtf.N;
                put(inside ? response[sample - delay] : 0.0F);
            }
        }
    }
}

// The format is little-endian on every platform.
void HrtfSet::put(std::uint32_t value) {
    for (std::uint32_t shift = 0; shift < 32U; shift += 8U) {
        file.push_back(static_cast<std::byte>((value >> shift) & 0xFFU));
    }
}

void HrtfSet::put(float value) {
    put(std::bit_cast<std::uint32_t>(value));
}

} // namespace audio_sofa_plugin
