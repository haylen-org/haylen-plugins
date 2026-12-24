#include "PackageFile.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <string>

#include "haylen/contract/c/HaylenIo.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace audio_sofa_plugin {

PackageFile::Held::~Held() {
    if (range != nullptr) {
        static_cast<const HaylenPlatformDataViewsTable*>(views.table)->release(views.self, range, nullptr);
    }

    static_cast<const HaylenIoPackageReaderTable*>(reader.table)->release(reader.self);
}

std::vector<char> PackageFile::read(HaylenObject file, HaylenObject dataViews, std::string_view path) {
    Held held(file, dataViews);
    const auto* reader = static_cast<const HaylenIoPackageReaderTable*>(file.table);
    const auto* views = static_cast<const HaylenPlatformDataViewsTable*>(dataViews.table);
    const std::uint64_t size = reader->getSize(file.self);
    if (size > kMaxSize) {
        throw std::runtime_error(std::format("The file \"{}\" holds {} bytes, more than the {} bytes of the largest set of head responses that the plugin reads.", path, size, kMaxSize));
    }

    Failure failure;
    failure.check(views->allocate(dataViews.self, std::min(size, kRange), &held.range, &failure.error));
    std::vector<char> bytes(static_cast<std::size_t>(size));
    std::uint64_t offset = 0;
    while (offset < size) {
        std::uint64_t read = 0;
        HaylenBytes range{};
        failure.check(reader->read(file.self, offset, held.range, &read, &failure.error));
        failure.check(views->read(dataViews.self, held.range, &range, &failure.error));
        if (read == 0 || read > range.size || read > size - offset) {
            throw std::runtime_error(std::format("The file \"{}\" ended before its size while it was read. Check that nothing changes it while the app runs.", path));
        }

        std::copy_n(static_cast<const char*>(range.data), static_cast<std::size_t>(read), bytes.begin() + static_cast<std::ptrdiff_t>(offset));
        offset += read;
    }

    return bytes;
}

void PackageFile::Failure::write(void* user, HaylenString text, HaylenString code) {
    static_cast<void>(code);
    static_cast<Failure*>(user)->message.assign(text.data, text.size);
}

void PackageFile::Failure::check(HaylenResult result) const {
    if (result != HAYLEN_RESULT_OK) {
        throw std::runtime_error(message);
    }
}

} // namespace audio_sofa_plugin
