#include "WindowsShare.hpp"

#include <shobjidl_core.h>

#include <fstream>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

namespace share_sheet_plugin {

WindowsShare::WindowsShare(ShareSheetBridge value) : bridge(std::move(value)), session(std::make_shared<WindowsShareSession>(bridge)) {}

WindowsShare::~WindowsShare() {
    requests.revoke();
    choices.revoke();
    session->close();
}

void WindowsShare::show(std::uint64_t call, const HaylenPlatformNativeHandlesHandles& handles, ShareRequest request) {
    if (session->isShowing()) {
        bridge.fail(call, "busy", "The share sheet already shows.");
        return;
    }

    try {
        join();
    } catch (const winrt::hresult_error& error) {
        bridge.fail(call, "failed", "Windows did not show its share UI: " + winrt::to_string(error.message()));
        return;
    }

    const auto handle = reinterpret_cast<HWND>(static_cast<std::uintptr_t>(handles.window));
    WindowsShareSession::Content content;
    if (request.text) {
        content.text = winrt::to_hstring(*request.text).c_str();
    }
    if (request.url) {
        try {
            content.url = Uri(winrt::to_hstring(*request.url));
        } catch (const winrt::hresult_error&) {
            bridge.fail(call, "invalidUrl", "The url \"" + *request.url + "\" of the share is not valid.");
            return;
        }
    }
    content.files = std::move(request.files);

    // Windows refuses a share without a title, so a share without one takes the title of the window of the app.
    content.title = request.title ? std::wstring(winrt::to_hstring(*request.title).c_str()) : readTitle(handle);

    try {
        present(handle, {.call = call, .content = std::move(content)});
    } catch (const winrt::hresult_error& error) {
        session->close();
        bridge.fail(call, "failed", "Windows did not show its share UI: " + winrt::to_string(error.message()));
    }
}

// The first share joins the frame thread to a single-threaded apartment, which the share UI of the window needs, and the end of the object leaves it. A thread that is in an apartment of another kind already stays in that one.
void WindowsShare::join() {
    if (apartment) {
        return;
    }

    apartment.emplace(RO_INIT_SINGLETHREADED);
    const HRESULT joined = *apartment;
    if (FAILED(joined) && joined != RPC_E_CHANGED_MODE) {
        apartment.reset();
        winrt::throw_hresult(joined);
    }
}

void WindowsShare::present(HWND handle, WindowsShareSession::Showing showing) {
    const auto interop = winrt::get_activation_factory<DataTransferManager, IDataTransferManagerInterop>();
    if (window != handle) {
        DataTransferManager manager{nullptr};
        winrt::check_hresult(interop->GetForWindow(handle, winrt::guid_of<DataTransferManager>(), winrt::put_abi(manager)));
        listen(handle, manager);
    }

    session->begin(std::move(showing));
    winrt::check_hresult(interop->ShowShareUIForWindow(handle));
}

// The data manager of a window lives as long as the window, so the plugin hears its events once per window, and each event serves the share that shows. Windows asks for the data in an event that must not block, so the plugin fills it on its own thread under a deferral.
void WindowsShare::listen(HWND handle, const DataTransferManager& manager) {
    // clang-format off
    requests = manager.DataRequested(winrt::auto_revoke, [this](const DataTransferManager&, const DataRequestedEventArgs& args) {
        const DataRequestDeferral deferral = args.Request().GetDeferral();
        worker.post([this, args, deferral] { fill(args, deferral); });
    });
    choices = manager.TargetApplicationChosen(winrt::auto_revoke, [this](const DataTransferManager&, const winrt::Windows::ApplicationModel::DataTransfer::TargetApplicationChosenEventArgs& args) {
        session->setTarget(winrt::to_string(args.ApplicationName()));
    });
    // clang-format on
    window = handle;
}

// Writes the files of the share, opens them as storage files and hands Windows the data, on the thread of the plugin. The package of each share answers the call of that share alone.
void WindowsShare::fill(const DataRequestedEventArgs& args, const DataRequestDeferral& deferral) const {
    const std::optional<WindowsShareSession::Showing> showing = session->getShowing();
    if (!showing) {
        deferral.Complete();
        return;
    }

    const std::uint64_t call = showing->call;
    const WindowsShareSession::Content& content = showing->content;
    const std::weak_ptr<WindowsShareSession> sharing = session;
    try {
        const DataPackage package = args.Request().Data();
        package.Properties().Title(content.title);
        if (content.text) {
            package.SetText(*content.text);
        }
        if (content.url) {
            package.SetWebLink(*content.url);
        }
        if (!content.files.empty()) {
            package.SetStorageItems(stage(content.files));
        }
        // clang-format off
        package.ShareCompleted([call, sharing](const DataPackage&, const winrt::Windows::ApplicationModel::DataTransfer::ShareCompletedEventArgs& completion) {
            const auto shareTarget = completion.ShareTarget();
            if (const auto living = sharing.lock()) {
                living->finish(call, true, shareTarget ? winrt::to_string(shareTarget.AppUserModelId()) : std::string());
            }
        });
        package.ShareCanceled([call, sharing](const DataPackage&, const winrt::Windows::Foundation::IInspectable&) {
            if (const auto living = sharing.lock()) {
                living->finish(call, false, {});
            }
        });
        // clang-format on
        deferral.Complete();
    } catch (const winrt::hresult_error& error) {
        refuse(args, deferral, call, "The files of the share could not be written: " + winrt::to_string(error.message()));
    } catch (const std::filesystem::filesystem_error& error) {
        refuse(args, deferral, call, std::string("The files of the share could not be written: ") + error.what());
    }
}

// Tells the share UI why the data is missing and fails the call.
void WindowsShare::refuse(const DataRequestedEventArgs& args, const DataRequestDeferral& deferral, std::uint64_t call, const std::string& message) const {
    args.Request().FailWithDisplayText(winrt::to_hstring(message));
    deferral.Complete();
    session->fail(call, message);
}

std::wstring WindowsShare::readTitle(HWND handle) {
    std::wstring caption(static_cast<std::size_t>(GetWindowTextLengthW(handle)) + 1, L'\0');
    caption.resize(static_cast<std::size_t>(GetWindowTextW(handle, caption.data(), static_cast<int>(caption.size()))));
    return caption;
}

// The folder `share-sheet` of the app in the temporary folder, named after the executable of the app, since the temporary folder of Windows belongs to every app of the person.
std::filesystem::path WindowsShare::getFolder() {
    std::wstring executable(MAX_PATH, L'\0');
    executable.resize(GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size())));
    return std::filesystem::temp_directory_path() / (std::filesystem::path(executable).stem().wstring() + L"-share-sheet");
}

WindowsShare::StorageItems WindowsShare::stage(const std::vector<ShareRequest::File>& files) const {
    const std::filesystem::path folder = getFolder();
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);

    StorageItems items = winrt::single_threaded_vector<winrt::Windows::Storage::IStorageItem>();
    for (const ShareRequest::File& file : files) {
        const winrt::hstring name = winrt::to_hstring(file.name);
        const std::filesystem::path path = folder / std::wstring_view(name);
        std::ofstream stream(path, std::ios::binary);
        stream.write(reinterpret_cast<const char*>(file.bytes.data()), static_cast<std::streamsize>(file.bytes.size()));
        stream.close();
        if (!stream) {
            throw std::filesystem::filesystem_error("The file did not write", path, std::make_error_code(std::errc::io_error));
        }
        items.Append(worker.finish(winrt::Windows::Storage::StorageFile::GetFileFromPathAsync(path.wstring())));
    }
    return items;
}

} // namespace share_sheet_plugin
