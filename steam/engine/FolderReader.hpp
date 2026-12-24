#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/contract/c/HaylenPlatform.h"

namespace steam_plugin {

// A file of a folder package, which every thread reads in ranges, one read at a time.
class FolderReader final {
  public:
    static const HaylenIoPackageReaderTable kTable;

    // Opens the file and answers nothing when it cannot be read. The data views of the engine fill the views that the reads name.
    [[nodiscard]] static std::unique_ptr<FolderReader> open(const std::filesystem::path& path, HaylenObject dataViews);

  private:
    FolderReader(std::ifstream stream, std::uint64_t length, HaylenObject dataViews) : file(std::move(stream)), size(length), views(dataViews) {}

    static uint64_t getSize(void* self);
    static HaylenResult read(void* self, uint64_t offset, varn_dataview* target, uint64_t* result, HaylenError* error);
    static bool isWaiting(void* self, uint64_t offset);
    static void release(void* self);

    std::mutex reading;
    std::ifstream file;
    std::uint64_t size = 0;
    HaylenObject views{};
    std::vector<char> buffer;
};

} // namespace steam_plugin
