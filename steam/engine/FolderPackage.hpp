#pragma once

#include <filesystem>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenIo.h"

namespace steam_plugin {

// The files of a folder on disk as a package that the engine mounts over the package of the app, such as an item of the Workshop that Steam installed. Every thread lists and opens its files by paths relative to the folder, and a path that leaves the folder names no file.
class FolderPackage final {
  public:
    static const HaylenIoPackageTable kTable;

    FolderPackage(std::filesystem::path value, HaylenObject dataViews) : root(std::move(value)), views(dataViews) {}

  private:
    [[nodiscard]] std::optional<std::filesystem::path> locate(HaylenString path) const;

    static HaylenResult list(void* self, HaylenString directory, HaylenSink files, HaylenError* error);
    static HaylenResult exists(void* self, HaylenString path, bool* result, HaylenError* error);
    static HaylenResult getSize(void* self, HaylenString path, uint64_t* result, HaylenError* error);
    static HaylenResult open(void* self, HaylenString path, HaylenObject* result, HaylenError* error);
    static void release(void* self);

    std::filesystem::path root;
    HaylenObject views{};
};

} // namespace steam_plugin
