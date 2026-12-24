#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"

namespace audio_sofa_plugin {

// Reads a whole file of the package of the app through the reader that the engine opens and a data view of the engine, a range at a time, on any thread.
class PackageFile final {
  public:
    // The largest file that the plugin reads, far above the measured sets of heads, so a wrong file never takes the memory of the device.
    static constexpr std::uint64_t kMaxSize = 64ULL * 1024ULL * 1024ULL;

    // Reads the file and releases its reader. Throws std::runtime_error with a sentence that names the file when it is too large or does not read.
    [[nodiscard]] static std::vector<char> read(HaylenObject reader, HaylenObject views, std::string_view path);

  private:
    static constexpr std::uint64_t kRange = 64ULL * 1024ULL;

    // Releases the reader and the data view once the reading ends.
    struct Held {
        HaylenObject reader{};
        HaylenObject views{};
        varn_dataview* range = nullptr;

        Held(HaylenObject file, HaylenObject dataViews) noexcept : reader(file), views(dataViews) {}
        Held(const Held&) = delete;
        Held& operator=(const Held&) = delete;
        ~Held();
    };

    // Keeps the sentence of a call of the engine that failed, which becomes the message of the failure.
    struct Failure {
        std::string message;
        HaylenError error{this, &Failure::write};

        Failure() = default;
        Failure(const Failure&) = delete;
        Failure& operator=(const Failure&) = delete;

        static void write(void* user, HaylenString text, HaylenString code);
        void check(HaylenResult result) const;
    };
};

} // namespace audio_sofa_plugin
