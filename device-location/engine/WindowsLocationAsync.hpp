#pragma once

#include <array>
#include <atomic>
#include <memory>

#include <windows.h>

#include <windows.foundation.h>
#include <wrl/client.h>
#include <wrl/event.h>
#include <wrl/wrappers/corewrappers.h>

namespace device_location_plugin {

// Waits on the thread of the plugin for an asynchronous operation of the Windows Runtime.
class WindowsLocationAsync final {
  public:
    // Returns the status that the operation ended with, which its `GetResults` follows, or cancels it and returns `Canceled` once `ending` is set.
    template <typename Result> static ABI::Windows::Foundation::AsyncStatus wait(ABI::Windows::Foundation::IAsyncOperation<Result>* operation, HANDLE ending) {
        using ABI::Windows::Foundation::AsyncStatus;
        using Completed = ABI::Windows::Foundation::IAsyncOperationCompletedHandler<Result>;

        // The handler shares the outcome, since it may run after a wait that `ending` cut short.
        const auto outcome = std::make_shared<Outcome>();
        // clang-format off
        const auto completed = Microsoft::WRL::Callback<Completed>([outcome](ABI::Windows::Foundation::IAsyncOperation<Result>*, AsyncStatus status) {
            outcome->status = status;
            SetEvent(outcome->finished.Get());
            return S_OK;
        });
        // clang-format on
        if (FAILED(operation->put_Completed(completed.Get()))) {
            return AsyncStatus::Error;
        }

        const std::array<HANDLE, 2> events{outcome->finished.Get(), ending};
        if (WaitForMultipleObjects(static_cast<DWORD>(events.size()), events.data(), FALSE, INFINITE) == WAIT_OBJECT_0) {
            return outcome->status;
        }

        Microsoft::WRL::ComPtr<ABI::Windows::Foundation::IAsyncInfo> information;
        if (SUCCEEDED(operation->QueryInterface(IID_PPV_ARGS(&information)))) {
            information->Cancel();
        }
        return AsyncStatus::Canceled;
    }

  private:
    struct Outcome {
        Microsoft::WRL::Wrappers::Event finished{CreateEventExW(nullptr, nullptr, CREATE_EVENT_MANUAL_RESET, EVENT_ALL_ACCESS)};
        std::atomic<ABI::Windows::Foundation::AsyncStatus> status{ABI::Windows::Foundation::AsyncStatus::Error};
    };
};

} // namespace device_location_plugin
