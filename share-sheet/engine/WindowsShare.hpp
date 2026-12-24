#pragma once

#include <windows.h>

#include <roapi.h>
#include <wrl/wrappers/corewrappers.h>

#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "ShareRequest.hpp"
#include "ShareSheetBridge.hpp"
#include "WindowsShareSession.hpp"
#include "WindowsShareWorker.hpp"

namespace share_sheet_plugin {

// The share of Windows: the share UI of `IDataTransferManagerInterop` over the window of the app, called with C++/WinRT. The handler runs on the frame thread, which owns the window of the app, and shows the UI there. Windows asks for the data once the UI shows, and the plugin hands it over with a deferral from a thread of its own, which writes the files of the share into a folder of its own in the temporary folder, emptied before every share, and opens them as storage files. The anchor of a share changes nothing, since Windows places its share UI itself.
class WindowsShare final {
  public:
    explicit WindowsShare(ShareSheetBridge value);
    WindowsShare(const WindowsShare&) = delete;
    WindowsShare& operator=(const WindowsShare&) = delete;

    // Ends the share that shows and uncovers the app. Windows has no call that closes its share UI, which stays until the person closes it.
    ~WindowsShare();

    // Called on the frame thread.
    void show(std::uint64_t call, const HaylenPlatformNativeHandlesHandles& handles, ShareRequest request);

  private:
    using DataPackage = winrt::Windows::ApplicationModel::DataTransfer::DataPackage;
    using DataRequestDeferral = winrt::Windows::ApplicationModel::DataTransfer::DataRequestDeferral;
    using DataRequestedEventArgs = winrt::Windows::ApplicationModel::DataTransfer::DataRequestedEventArgs;
    using DataTransferManager = winrt::Windows::ApplicationModel::DataTransfer::DataTransferManager;
    using Uri = winrt::Windows::Foundation::Uri;
    using StorageItems = winrt::Windows::Foundation::Collections::IVector<winrt::Windows::Storage::IStorageItem>;

    void join();
    void present(HWND handle, WindowsShareSession::Showing showing);
    void listen(HWND handle, const DataTransferManager& manager);
    void fill(const DataRequestedEventArgs& args, const DataRequestDeferral& deferral) const;
    void refuse(const DataRequestedEventArgs& args, const DataRequestDeferral& deferral, std::uint64_t call, const std::string& message) const;
    [[nodiscard]] StorageItems stage(const std::vector<ShareRequest::File>& files) const;
    [[nodiscard]] static std::wstring readTitle(HWND handle);
    [[nodiscard]] static std::filesystem::path getFolder();

    // The apartment of the frame thread, declared first so everything of the Windows Runtime below it is released before the thread leaves.
    std::optional<Microsoft::WRL::Wrappers::RoInitializeWrapper> apartment;
    ShareSheetBridge bridge;
    std::shared_ptr<WindowsShareSession> session;
    WindowsShareWorker worker;
    HWND window = nullptr;
    DataTransferManager::DataRequested_revoker requests;
    DataTransferManager::TargetApplicationChosen_revoker choices;
};

} // namespace share_sheet_plugin
