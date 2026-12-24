#include "FolderReader.hpp"

#include <algorithm>
#include <system_error>
#include <utility>

#include "Contract.hpp"

namespace steam_plugin {

const HaylenIoPackageReaderTable FolderReader::kTable{&FolderReader::getSize, &FolderReader::read, &FolderReader::isWaiting, &FolderReader::release};

std::unique_ptr<FolderReader> FolderReader::open(const std::filesystem::path& path, HaylenObject dataViews) {
    std::error_code failure;
    const std::uintmax_t length = std::filesystem::file_size(path, failure);
    std::ifstream stream(path, std::ios::binary);
    if (failure || !stream) {
        return nullptr;
    }

    return std::unique_ptr<FolderReader>(new FolderReader(std::move(stream), length, dataViews));
}

uint64_t FolderReader::getSize(void* self) {
    return static_cast<const FolderReader*>(self)->size;
}

HaylenResult FolderReader::read(void* self, uint64_t offset, varn_dataview* target, uint64_t* result, HaylenError* error) {
    auto* reader = static_cast<FolderReader*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        const auto* views = static_cast<const HaylenPlatformDataViewsTable*>(reader->views.table);
        HaylenBytes held{};
        const HaylenResult measured = views->read(reader->views.self, target, &held, error);
        if (measured != HAYLEN_RESULT_OK) {
            return measured;
        }

        const std::uint64_t wanted = offset < reader->size ? std::min<std::uint64_t>(held.size, reader->size - offset) : 0;
        const std::scoped_lock lock(reader->reading);
        reader->buffer.resize(wanted);
        reader->file.clear();
        reader->file.seekg(static_cast<std::streamoff>(offset));
        reader->file.read(reader->buffer.data(), static_cast<std::streamsize>(wanted));
        if (static_cast<std::uint64_t>(reader->file.gcount()) != wanted) {
            return Contract::fail(error, HAYLEN_RESULT_FAILED, "A file of an item of the Workshop could not be read. Verify the files of the item in Steam.");
        }

        const HaylenResult written = views->write(reader->views.self, target, 0, {reader->buffer.data(), reader->buffer.size()}, error);
        *result = written == HAYLEN_RESULT_OK ? wanted : 0;
        return written;
    });
}

bool FolderReader::isWaiting(void*, uint64_t) {
    return false;
}

void FolderReader::release(void* self) {
    delete static_cast<FolderReader*>(self);
}

} // namespace steam_plugin
