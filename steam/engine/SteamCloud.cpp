#include "SteamCloud.hpp"

#include <memory>
#include <string>
#include <vector>

namespace steam_plugin {

void SteamCloud::run(std::string_view method, const Json& params, std::span<const HaylenBytes> buffers, const SteamReply& reply) {
    const std::string name = params.value("name", std::string());
    if (method == "cloudWrite") {
        write(name, params, buffers, reply);
    } else if (method == "cloudRead") {
        read(name, reply);
    } else if (method == "cloudDelete") {
        reply.resolve(client.getInterfaces().storage->FileDelete(name.c_str()));
    } else if (method == "cloudFiles") {
        reply.resolve(getFiles());
    }
}

// The bytes of the call belong to it only until its handler returns, so the write keeps a copy until Steam answers.
void SteamCloud::write(const std::string& name, const Json& params, std::span<const HaylenBytes> buffers, const SteamReply& reply) {
    const std::size_t index = params.value("bytes", Json::object()).value("$bytes", std::size_t{0});
    if (index >= buffers.size()) {
        reply.reject("invalid", "The call \"cloudWriteAsync\" takes the bytes of the file.");
        return;
    }

    const auto* first = static_cast<const std::uint8_t*>(buffers[index].data);
    auto bytes = std::make_shared<std::vector<std::uint8_t>>(first, first + buffers[index].size);
    const SteamAPICall_t call = client.getInterfaces().storage->FileWriteAsync(name.c_str(), bytes->data(), static_cast<std::uint32_t>(bytes->size()));

    // clang-format off
    client.await(group, call, RemoteStorageFileWriteAsyncComplete_t::k_iCallback, [reply, bytes, name](const void* data, bool failed) {
        const auto* written = static_cast<const RemoteStorageFileWriteAsyncComplete_t*>(data);
        if (failed || written->m_eResult != k_EResultOK) {
            reply.reject("failed", "Steam Cloud did not write \"" + name + "\". The cloud of the app may be full, or turned off for the user or the app.");
            return;
        }
        reply.resolve(true);
    });
    // clang-format on
}

void SteamCloud::read(const std::string& name, const SteamReply& reply) {
    ISteamRemoteStorage* storage = client.getInterfaces().storage;
    if (!storage->FileExists(name.c_str())) {
        reply.reject("notFound", "Steam Cloud holds no file \"" + name + "\" for the user.");
        return;
    }

    const auto size = static_cast<std::uint32_t>(storage->GetFileSize(name.c_str()));
    const SteamAPICall_t call = storage->FileReadAsync(name.c_str(), 0, size);

    // clang-format off
    client.await(group, call, RemoteStorageFileReadAsyncComplete_t::k_iCallback, [this, reply, name](const void* data, bool failed) {
        const auto* finished = static_cast<const RemoteStorageFileReadAsyncComplete_t*>(data);
        if (failed || finished->m_eResult != k_EResultOK) {
            reply.reject("failed", "Steam Cloud did not read \"" + name + "\". Try again once Steam is connected.");
            return;
        }

        std::vector<std::uint8_t> bytes(finished->m_cubRead);
        client.getInterfaces().storage->FileReadAsyncComplete(finished->m_hFileReadAsync, bytes.data(), finished->m_cubRead);
        reply.resolve(Json{{"$bytes", 0}}, bytes);
    });
    // clang-format on
}

SteamCloud::Json SteamCloud::getFiles() const {
    ISteamRemoteStorage* storage = client.getInterfaces().storage;
    Json list = Json::array();
    const std::int32_t count = storage->GetFileCount();
    for (std::int32_t index = 0; index < count; ++index) {
        std::int32_t size = 0;
        const char* name = storage->GetFileNameAndSize(index, &size);
        list.push_back({{"name", name}, {"size", size}, {"time", storage->GetFileTimestamp(name)}});
    }

    return list;
}

} // namespace steam_plugin
