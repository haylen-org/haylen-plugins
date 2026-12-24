#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include <windows.h>

#include <windows.devices.geolocation.h>
#include <windows.foundation.h>
#include <wrl/client.h>

#include "DeviceLocationBridge.hpp"
#include "WindowsLocationWatch.hpp"
#include "WindowsLocationWorker.hpp"

namespace device_location_plugin {

// The desktop half of the Device Location plugin on Windows, in the desktop player and the Windows app: one fix and the updates of the `Geolocator` of the Windows Runtime, and the handlers of the permissions `location`, `preciseLocation` and `backgroundLocation`, which the capability `location` of the privacy settings of Windows answers for all three, since a desktop app keeps running in the background as in use and Windows gives the precision its settings allow. The handlers run on the frame thread and hand their work to the thread of the plugin, which alone touches the watch and answers the calls, while the fixes and the updates arrive on threads of the Windows Runtime.
class WindowsLocation final {
  public:
    static constexpr const auto& kMethods = DeviceLocationBridge::kMethods;

    explicit WindowsLocation(DeviceLocationBridge value);
    WindowsLocation(const WindowsLocation&) = delete;
    WindowsLocation& operator=(const WindowsLocation&) = delete;
    // Ends the watch and the prompt that waits, and waits for the thread. A fix on its way ends later within its timeout and answers nobody.
    ~WindowsLocation();

    void handle(const HaylenPlatformNativeCallsCall& call);
    void cancel(std::uint64_t call) const;

  private:
    using Json = DeviceLocationBridge::Json;
    using GeolocatorPointer = Microsoft::WRL::ComPtr<ABI::Windows::Devices::Geolocation::IGeolocator>;
    using Fix = ABI::Windows::Foundation::IAsyncOperation<ABI::Windows::Devices::Geolocation::Geoposition*>;

    [[nodiscard]] static std::string describeResult(HRESULT result);

    void current(std::uint64_t call, const Json& params);
    void watch(std::uint64_t call, const Json& params);
    void stop(std::uint64_t call);
    void answerPermission(std::uint64_t call, const Json& params, bool asking);

    // Asks for the location where the app does not hold it yet, and fails the call with the refusal of `permission` where the person or the system refuses it. A Windows that tells nothing lets the use try.
    [[nodiscard]] bool require(std::uint64_t call, std::string_view permission) const;
    // Makes a `Geolocator` at the accuracy the call asks for, or fails the call where Windows has no location or the person turned it off.
    [[nodiscard]] GeolocatorPointer open(std::uint64_t call, bool precise) const;
    // Asks for a fresh fix, which ends on a thread of the Windows Runtime, so the thread of the plugin goes on meanwhile. The operation holds the `Geolocator` and a bridge of its own until it ends, which may be after the plugin.
    void locate(std::uint64_t call, const GeolocatorPointer& geolocator, bool precise, double timeout) const;
    static void settle(const DeviceLocationBridge& answers, std::uint64_t call, Fix* finished, ABI::Windows::Foundation::AsyncStatus status, bool precise, double timeout);
    // Sends every place of the `Geolocator` as a batched event, and ends the watch when the person turns the location off or Windows refuses it.
    [[nodiscard]] std::unique_ptr<WindowsLocationWatch> follow(std::uint64_t call, const GeolocatorPointer& geolocator);
    // Ends a watch that Windows stopped, with the refusal when the person took the location back and the sentence of a location that is off otherwise.
    void endWatch();

    DeviceLocationBridge bridge;
    std::unique_ptr<WindowsLocationWatch> watching;
    // The callbacks of a watch that ends may still run, so they reach the thread only while it is there.
    std::shared_ptr<WindowsLocationWorker> worker = std::make_shared<WindowsLocationWorker>();
};

} // namespace device_location_plugin
