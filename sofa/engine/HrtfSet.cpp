#include "HrtfSet.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>
#include <new>
#include <numbers>
#include <stdexcept>
#include <string>

#include <mysofa.h>

namespace sofa {

HrtfSet::Loaded::~Loaded() {
    mysofa_free(hrtf);
}

// The engine places the left ear first, as a SOFA file of the convention `SimpleFreeFieldHRIR` does.
HrtfSet HrtfSet::read(std::string_view path, std::span<const char> bytes, std::uint32_t rate) {
    int error = MYSOFA_OK;
    const Loaded loaded(mysofa_load_data(bytes.data(), bytes.size(), &error));
    if (error == MYSOFA_NO_MEMORY) {
        throw std::bad_alloc();
    }

    if (loaded.hrtf == nullptr || error != MYSOFA_OK) {
        throw std::runtime_error(std::format("The file \"{}\" {}", path, describe(error)));
    }

    error = mysofa_check(loaded.hrtf);
    if (error != MYSOFA_OK) {
        throw std::runtime_error(std::format("The file \"{}\" {}", path, describe(error)));
    }

    MYSOFA_HRTF& hrtf = *loaded.hrtf;
    if (hrtf.R != kEars) {
        throw std::runtime_error(std::format("The file \"{}\" holds {} receivers, and a set of the responses of a head holds two, the left ear and then the right one.", path, hrtf.R));
    }

    mysofa_tospherical(loaded.hrtf);
    if (hrtf.DataSamplingRate.values[0] != static_cast<float>(rate)) {
        error = mysofa_resample(loaded.hrtf, static_cast<float>(rate));
        if (error == MYSOFA_NO_MEMORY) {
            throw std::bad_alloc();
        }

        if (error != MYSOFA_OK) {
            throw std::runtime_error(std::format("The responses of the file \"{}\" cannot be resampled to the {} hertz of the audio. Save the file at that rate.", path, rate));
        }
    }

    HrtfSet set;
    set.sampleRate = rate;
    set.write(hrtf, path);
    return set;
}

std::string_view HrtfSet::describe(int error) noexcept {
    if (error == MYSOFA_INVALID_FORMAT || error == MYSOFA_READ_ERROR || error == MYSOFA_UNSUPPORTED_FORMAT) {
        return "is no SOFA file or is damaged. Save it again as a SOFA file of the convention \"SimpleFreeFieldHRIR\".";
    }

    return "holds no set of head responses that the plugin reads. Save it as a SOFA file of the convention \"SimpleFreeFieldHRIR\", with the impulse responses of the two ears for each direction.";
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

} // namespace sofa
