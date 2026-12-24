#pragma once

#include <windows.h>

#include <shobjidl.h>

#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "DialogsRequest.hpp"
#include "SystemDialogsBridge.hpp"

namespace system_dialogs_plugin {

// The thread of the dialogs of Windows, which shows one after the other, owned by the window of the app, so the frame thread never waits for them. A message is a task dialog, and the pickers are the file dialogs of the shell. The thread lives in a single-threaded COM apartment with a message-only window, which receives the requests and closes a dialog that the app gave up, even while a dialog runs its modal loop. The thread holds the loop, so a dialog that closes only later, such as one that asks whether to replace a file, holds up nothing.
class WindowsDialogLoop final : public std::enable_shared_from_this<WindowsDialogLoop> {
  public:
    explicit WindowsDialogLoop(SystemDialogsBridge value);
    WindowsDialogLoop(const WindowsDialogLoop&) = delete;
    WindowsDialogLoop& operator=(const WindowsDialogLoop&) = delete;

    // Closes the dialog that shows, forgets those that wait and waits for the file that is being written, on the frame thread.
    void end();

    // Called on the frame thread.
    void show(std::uint64_t call, DialogsRequest request);

    // Closes a dialog that the app gave up, or forgets it while it still waits for its turn.
    void cancel(std::uint64_t call);

  private:
    static constexpr UINT kShowMessage = WM_APP + 1;
    static constexpr UINT kCancelMessage = WM_APP + 2;
    static constexpr UINT kEndMessage = WM_APP + 3;
    static constexpr int kFirstButton = 100;
    static constexpr const wchar_t* kWindowClass = L"HaylenDialogsPlugin";

    struct Queued {
        std::uint64_t call = 0;
        DialogsRequest request;
        HWND owner = nullptr;
        std::wstring ownerTitle;
    };

    // The dialog that shows, with the window of a task dialog once it exists or the file dialog that shows.
    struct Active {
        std::uint64_t call = 0;
        bool cancelled = false;
        HWND taskDialog = nullptr;
        IFileDialog* fileDialog = nullptr;
    };

    void run();
    [[nodiscard]] bool hasEnded();
    void showQueued();
    void closeActive();
    void showDialog(const Queued& queued);
    void showMessage(const Queued& queued);
    void showOpenFiles(const Queued& queued, const std::vector<DialogsRequest::Filter>& filters, IShellItem* folder);
    void showSaveFile(const Queued& queued);
    void showOpenFolder(const Queued& queued);
    static void prepare(IFileDialog& dialog, const std::string& title, const std::vector<DialogsRequest::Filter>& filters);
    [[nodiscard]] HRESULT showFileDialog(IFileDialog& dialog, HWND owner);
    [[nodiscard]] static std::wstring readPath(IShellItem& item);
    void fail(std::uint64_t call, const std::string& message, HRESULT result) const;
    [[nodiscard]] static std::wstring toWide(std::string_view text);
    [[nodiscard]] static std::string toUtf8(std::wstring_view text);
    void followTaskDialog(HWND dialog, UINT notification);
    static HRESULT CALLBACK taskDialogCallback(HWND dialog, UINT notification, WPARAM wParam, LPARAM lParam, LONG_PTR data);
    static LRESULT CALLBACK windowProcedure(HWND handle, UINT message, WPARAM wParam, LPARAM lParam);

    SystemDialogsBridge bridge;

    std::mutex mutex;
    std::deque<Queued> queue;
    Active active;
    HWND window = nullptr;
    bool started = false;
    bool ended = false;

    // Held while a file is written, which the end waits for, so a file that the person saved is always whole.
    std::mutex writing;

    // The state that only the thread of the dialogs touches.
    bool showing = false;
};

} // namespace system_dialogs_plugin
