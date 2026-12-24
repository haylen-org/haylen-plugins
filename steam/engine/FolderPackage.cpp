#include "FolderPackage.hpp"

#include <algorithm>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "Contract.hpp"
#include "FolderReader.hpp"

namespace steam_plugin {

const HaylenIoPackageTable FolderPackage::kTable{&FolderPackage::list, &FolderPackage::exists, &FolderPackage::getSize, &FolderPackage::open, &FolderPackage::release};

// A path of the package is relative with forward slashes, so an absolute path or a step to the parent names no file of the folder.
std::optional<std::filesystem::path> FolderPackage::locate(HaylenString path) const {
    const std::filesystem::path relative = std::filesystem::path(std::string(Contract::view(path))).lexically_normal();
    if (relative.is_absolute() || relative.has_root_name() || (!relative.empty() && *relative.begin() == "..")) {
        return std::nullopt;
    }

    return root / relative;
}

HaylenResult FolderPackage::list(void* self, HaylenString directory, HaylenSink files, HaylenError* error) {
    const auto* package = static_cast<const FolderPackage*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        const std::optional<std::filesystem::path> folder = package->locate(directory);
        std::error_code failure;
        if (!folder || !std::filesystem::is_directory(*folder, failure)) {
            return HAYLEN_RESULT_OK;
        }

        std::vector<std::string> paths;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(*folder, failure)) {
            if (entry.is_regular_file(failure)) {
                paths.push_back(entry.path().lexically_relative(package->root).generic_string());
            }
        }

        std::ranges::sort(paths);
        for (const std::string& path : paths) {
            HaylenIoPackageFile file{};
            file.header.type = HAYLEN_IO_PACKAGE_FILE_TYPE;
            file.path = Contract::text(path);
            files.write(files.user, &file);
        }
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult FolderPackage::exists(void* self, HaylenString path, bool* result, HaylenError* error) {
    const auto* package = static_cast<const FolderPackage*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        const std::optional<std::filesystem::path> file = package->locate(path);
        std::error_code failure;
        *result = file && std::filesystem::is_regular_file(*file, failure);
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult FolderPackage::getSize(void* self, HaylenString path, uint64_t* result, HaylenError* error) {
    const auto* package = static_cast<const FolderPackage*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        const std::optional<std::filesystem::path> file = package->locate(path);
        std::error_code failure;
        const std::uintmax_t size = file ? std::filesystem::file_size(*file, failure) : 0;
        if (!file || failure) {
            return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The item of the Workshop holds no file \"" + std::string(Contract::view(path)) + "\".");
        }

        *result = size;
        return HAYLEN_RESULT_OK;
    });
}

HaylenResult FolderPackage::open(void* self, HaylenString path, HaylenObject* result, HaylenError* error) {
    const auto* package = static_cast<const FolderPackage*>(self);
    return Contract::guard(error, [&]() -> HaylenResult {
        const std::optional<std::filesystem::path> file = package->locate(path);
        auto reader = file ? FolderReader::open(*file, package->views) : nullptr;
        if (reader == nullptr) {
            return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The item of the Workshop holds no file \"" + std::string(Contract::view(path)) + "\".");
        }

        *result = {&FolderReader::kTable, reader.release()};
        return HAYLEN_RESULT_OK;
    });
}

void FolderPackage::release(void* self) {
    delete static_cast<FolderPackage*>(self);
}

} // namespace steam_plugin
