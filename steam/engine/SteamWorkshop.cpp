#include "SteamWorkshop.hpp"

#include <array>
#include <filesystem>
#include <vector>

#include "Contract.hpp"
#include "FolderPackage.hpp"
#include "haylen/contract/c/HaylenIo.h"

namespace steam_plugin {

SteamWorkshop::SteamWorkshop(SteamClient& value, SteamBridge events, std::uint64_t owner, const Services& found) : client(value), bridge(events), group(owner), services(found) {
    listen();
}

void SteamWorkshop::run(std::string_view method, const Json& params, const SteamReply& reply) {
    ISteamUGC* workshop = client.getInterfaces().workshop;
    const PublishedFileId_t item = std::stoull(params.value("id", std::string("0")));
    if (method == "workshopItems") {
        reply.resolve(getItems());
    } else if (method == "queryWorkshop") {
        query(params, reply);
    } else if (method == "subscribe" || method == "unsubscribe") {
        const bool subscribing = method == "subscribe";
        const SteamAPICall_t call = subscribing ? workshop->SubscribeItem(item) : workshop->UnsubscribeItem(item);
        const int expected = subscribing ? static_cast<int>(RemoteStorageSubscribePublishedFileResult_t::k_iCallback) : static_cast<int>(RemoteStorageUnsubscribePublishedFileResult_t::k_iCallback);
        // clang-format off
        client.await(group, call, expected, [reply](const void* data, bool failed) {
            // Both results of a subscription start with their result code.
            const EResult result = failed ? k_EResultFail : *static_cast<const EResult*>(data);
            if (result != k_EResultOK) {
                reply.reject("failed", "Steam did not change the subscription of the item of the Workshop. Check the connection of Steam and try again.");
                return;
            }
            reply.resolve(true);
        });
        // clang-format on
    } else if (method == "downloadItem") {
        reply.resolve(workshop->DownloadItem(item, params.value("highPriority", true)));
    } else if (method == "mountWorkshopItem") {
        mount(item, reply);
    } else if (method == "unmountWorkshopItem") {
        removeMount(item);
        reply.resolve(true);
    } else if (method == "createItem") {
        create(reply);
    } else if (method == "submitItem") {
        submit(item, params, reply);
    }
}

SteamWorkshop::Json SteamWorkshop::getItems() const {
    ISteamUGC* workshop = client.getInterfaces().workshop;
    std::vector<PublishedFileId_t> items(workshop->GetNumSubscribedItems());
    items.resize(workshop->GetSubscribedItems(items.data(), static_cast<std::uint32_t>(items.size())));
    Json list = Json::array();
    for (const PublishedFileId_t item : items) {
        list.push_back(describe(item));
    }

    return list;
}

SteamWorkshop::Json SteamWorkshop::describe(PublishedFileId_t item) const {
    ISteamUGC* workshop = client.getInterfaces().workshop;
    const std::uint32_t state = workshop->GetItemState(item);
    std::uint64_t size = 0;
    std::uint32_t time = 0;
    std::array<char, 1024> folder{};
    const bool installed = (state & k_EItemStateInstalled) != 0 && workshop->GetItemInstallInfo(item, &size, folder.data(), static_cast<std::uint32_t>(folder.size()), &time);
    Json description = Json::object();
    description["id"] = std::to_string(item);
    description["installed"] = installed;
    description["needsUpdate"] = (state & k_EItemStateNeedsUpdate) != 0;
    description["downloading"] = (state & (k_EItemStateDownloading | k_EItemStateDownloadPending)) != 0;
    description["size"] = size;
    description["time"] = time;
    description["mounted"] = mounted.contains(item);
    return description;
}

SteamWorkshop::Json SteamWorkshop::describe(const SteamUGCDetails_t& details) {
    Json description = Json::object();
    description["id"] = std::to_string(details.m_nPublishedFileId);
    description["title"] = details.m_rgchTitle;
    description["description"] = details.m_rgchDescription;
    description["owner"] = std::to_string(details.m_ulSteamIDOwner);
    description["votesUp"] = details.m_unVotesUp;
    description["votesDown"] = details.m_unVotesDown;
    description["score"] = details.m_flScore;
    description["tags"] = details.m_rgchTags;
    return description;
}

void SteamWorkshop::query(const Json& params, const SteamReply& reply) {
    ISteamUGC* workshop = client.getInterfaces().workshop;
    const AppId_t app = client.getAppId();
    const UGCQueryHandle_t handle = workshop->CreateQueryAllUGCRequest(readSort(params.value("sort", std::string("votes"))), k_EUGCMatchingUGCType_Items, app, app, params.value("page", 1U));
    if (params.contains("text")) {
        workshop->SetSearchText(handle, params.value("text", std::string()).c_str());
    }

    // clang-format off
    client.await(group, workshop->SendQueryUGCRequest(handle), SteamUGCQueryCompleted_t::k_iCallback, [this, reply, handle](const void* data, bool failed) {
        ISteamUGC* steamWorkshop = client.getInterfaces().workshop;
        const auto* completed = static_cast<const SteamUGCQueryCompleted_t*>(data);
        if (failed || completed->m_eResult != k_EResultOK) {
            steamWorkshop->ReleaseQueryUGCRequest(handle);
            reply.reject("failed", "Steam did not search the Workshop. Check the connection of Steam and try again.");
            return;
        }

        Json items = Json::array();
        for (std::uint32_t index = 0; index < completed->m_unNumResultsReturned; ++index) {
            SteamUGCDetails_t details{};
            if (steamWorkshop->GetQueryUGCResult(handle, index, &details)) {
                items.push_back(describe(details));
            }
        }
        steamWorkshop->ReleaseQueryUGCRequest(handle);
        reply.resolve({{"items", items}, {"total", completed->m_unTotalMatchingResults}});
    });
    // clang-format on
}

// The mount lasts until the app unmounts it or the engine stops, whose owner ends every mount.
void SteamWorkshop::mount(PublishedFileId_t item, const SteamReply& reply) {
    if (services.mounts.table == nullptr || services.views.table == nullptr) {
        reply.reject("unsupported", "The engine of the app mounts no packages, so the item of the Workshop cannot be mounted.");
        return;
    }

    std::uint64_t size = 0;
    std::uint32_t time = 0;
    std::array<char, 1024> folder{};
    if (!client.getInterfaces().workshop->GetItemInstallInfo(item, &size, folder.data(), static_cast<std::uint32_t>(folder.size()), &time)) {
        reply.reject("notFound", "The item " + std::to_string(item) + " of the Workshop is not installed. Subscribe to it and wait for the event \"workshopItemInstalled\".");
        return;
    }

    removeMount(item);
    const std::string name = "steam.workshop." + std::to_string(item);
    const HaylenObject package{&FolderPackage::kTable, new FolderPackage(std::filesystem::path(folder.data()), services.views)};
    HaylenHandle handle = 0;
    const auto* table = static_cast<const HaylenIoMountsTable*>(services.mounts.table);
    if (table->add(services.mounts.self, Contract::text(name), package, services.owner, &handle, nullptr) != HAYLEN_RESULT_OK) {
        reply.reject("failed", "The engine did not mount the item " + std::to_string(item) + " of the Workshop.");
        return;
    }

    mounted.insert_or_assign(item, handle);
    reply.resolve(true);
}

void SteamWorkshop::removeMount(PublishedFileId_t item) {
    const auto found = mounted.find(item);
    if (found == mounted.end()) {
        return;
    }

    static_cast<const HaylenIoMountsTable*>(services.mounts.table)->remove(services.mounts.self, found->second, nullptr);
    mounted.erase(found);
}

void SteamWorkshop::create(const SteamReply& reply) {
    const SteamAPICall_t call = client.getInterfaces().workshop->CreateItem(client.getAppId(), k_EWorkshopFileTypeCommunity);

    // clang-format off
    client.await(group, call, CreateItemResult_t::k_iCallback, [reply](const void* data, bool failed) {
        const auto* created = static_cast<const CreateItemResult_t*>(data);
        if (failed || created->m_eResult != k_EResultOK) {
            reply.reject("failed", "Steam did not create the item of the Workshop. Check that the Workshop of the app is turned on in Steamworks.");
            return;
        }
        reply.resolve({{"id", std::to_string(created->m_nPublishedFileId)}, {"needsAgreement", created->m_bUserNeedsToAcceptWorkshopLegalAgreement}});
    });
    // clang-format on
}

void SteamWorkshop::submit(PublishedFileId_t item, const Json& params, const SteamReply& reply) {
    ISteamUGC* workshop = client.getInterfaces().workshop;
    const UGCUpdateHandle_t update = workshop->StartItemUpdate(client.getAppId(), item);
    if (params.contains("title")) {
        workshop->SetItemTitle(update, params.value("title", std::string()).c_str());
    }
    if (params.contains("description")) {
        workshop->SetItemDescription(update, params.value("description", std::string()).c_str());
    }
    if (params.contains("folder")) {
        workshop->SetItemContent(update, params.value("folder", std::string()).c_str());
    }
    if (params.contains("preview")) {
        workshop->SetItemPreview(update, params.value("preview", std::string()).c_str());
    }
    if (params.contains("visibility")) {
        workshop->SetItemVisibility(update, readVisibility(params.value("visibility", std::string("public"))));
    }

    const std::string note = params.value("note", std::string());
    // clang-format off
    client.await(group, workshop->SubmitItemUpdate(update, note.empty() ? nullptr : note.c_str()), SubmitItemUpdateResult_t::k_iCallback, [reply](const void* data, bool failed) {
        const auto* submitted = static_cast<const SubmitItemUpdateResult_t*>(data);
        if (failed || submitted->m_eResult != k_EResultOK) {
            reply.reject("failed", "Steam did not publish the item of the Workshop. Check its folder, its preview and the connection of Steam.");
            return;
        }
        reply.resolve({{"needsAgreement", submitted->m_bUserNeedsToAcceptWorkshopLegalAgreement}});
    });
    // clang-format on
}

void SteamWorkshop::listen() {
    // clang-format off
    client.listen(group, ItemInstalled_t::k_iCallback, [this](const void* data) {
        const auto& installed = *static_cast<const ItemInstalled_t*>(data);
        if (installed.m_unAppID == client.getAppId()) {
            bridge.emit("steam.workshopItemInstalled", Json{{"id", std::to_string(installed.m_nPublishedFileId)}}.dump());
        }
    });
    // clang-format on
}

EUGCQuery SteamWorkshop::readSort(std::string_view name) {
    if (name == "recent") {
        return k_EUGCQuery_RankedByPublicationDate;
    }
    if (name == "trend") {
        return k_EUGCQuery_RankedByTrend;
    }
    if (name == "subscriptions") {
        return k_EUGCQuery_RankedByTotalUniqueSubscriptions;
    }

    return k_EUGCQuery_RankedByVote;
}

ERemoteStoragePublishedFileVisibility SteamWorkshop::readVisibility(std::string_view name) {
    if (name == "friends") {
        return k_ERemoteStoragePublishedFileVisibilityFriendsOnly;
    }
    if (name == "private") {
        return k_ERemoteStoragePublishedFileVisibilityPrivate;
    }
    if (name == "unlisted") {
        return k_ERemoteStoragePublishedFileVisibilityUnlisted;
    }

    return k_ERemoteStoragePublishedFileVisibilityPublic;
}

} // namespace steam_plugin
