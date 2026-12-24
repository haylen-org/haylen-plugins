#include "BluetoothPlugin.hpp"

#include <span>
#include <utility>

#include "BluetoothFailure.hpp"

namespace bluetooth_plugin {

BluetoothPlugin::BluetoothPlugin(const BluetoothBridge& value) : bridge(value), central(bridge) {}

void BluetoothPlugin::handle(const HaylenPlatformNativeCallsCall& call) {
    const BluetoothRequest::Kind kind = BluetoothRequest::kindOf(std::string_view(call.method.data, call.method.size));
    const std::string_view params(call.params.data, call.params.size);
    try {
        BluetoothRequest request = BluetoothRequest::parse(kind, call.id, params, std::span(call.buffers, call.buffersCount));
        central.submit(std::move(request));
    } catch (const BluetoothFailure& failure) {
        bridge.fail(call.id, failure);
    }
}

void BluetoothPlugin::cancel(std::uint64_t call) {
    central.cancel(call);
}

} // namespace bluetooth_plugin
