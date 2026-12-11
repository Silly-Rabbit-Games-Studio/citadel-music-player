#include "rabbitstudio/audio/device_discovery.hpp"

#if defined(_WIN32)
#include <Windows.h>
#include <mmdeviceapi.h>
#include <propsys.h>
#include <propkeydef.h>
#include <Functiondiscoverykeys_devpkey.h>
#include <propvarutil.h>
#include <wrl/client.h>
#endif

namespace rabbitstudio {
namespace {

#if defined(_WIN32)
std::string utf8(const wchar_t* text) {
    if (text == nullptr || *text == L'\0') return {};
    const auto size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    std::string value(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, value.data(), size, nullptr, nullptr);
    value.pop_back();
    return value;
}

std::wstring endpoint_id(IMMDevice* device) {
    LPWSTR id = nullptr;
    if (device == nullptr || FAILED(device->GetId(&id))) return {};
    std::wstring value{id};
    CoTaskMemFree(id);
    return value;
}

std::string endpoint_name(IMMDevice* device) {
    Microsoft::WRL::ComPtr<IPropertyStore> properties;
    if (device == nullptr || FAILED(device->OpenPropertyStore(STGM_READ, &properties))) return {};
    PROPVARIANT value;
    PropVariantInit(&value);
    const auto result = properties->GetValue(PKEY_Device_FriendlyName, &value);
    const auto name = SUCCEEDED(result) && value.vt == VT_LPWSTR ? utf8(value.pwszVal) : std::string{};
    PropVariantClear(&value);
    return name;
}
#endif

}  // namespace

HostMediaProfile detect_host_media_profile() {
#if defined(_WIN32)
    return {HostPlatform::Windows, "Windows Graphics Capture", "WASAPI"};
#elif defined(__APPLE__)
    return {HostPlatform::MacOS, "ScreenCaptureKit", "Core Audio"};
#else
    return {HostPlatform::Linux, "PipeWire", "PipeWire"};
#endif
}

Result<std::vector<AudioDeviceInfo>> discover_native_audio_devices() {
#if !defined(_WIN32)
    return std::vector<AudioDeviceInfo>{};
#else
    // COM must outlive every COM object below, so it is released last (declared first).
    struct ComScope {
        HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        ~ComScope() {
            if (SUCCEEDED(result)) CoUninitialize();
        }
    } com;
    if (FAILED(com.result) && com.result != RPC_E_CHANGED_MODE) {
        return Error{ErrorCode::Internal, "Unable to initialize audio device discovery"};
    }
    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                IID_PPV_ARGS(&enumerator)))) {
        return Error{ErrorCode::Internal, "Unable to create the Windows audio device enumerator"};
    }

    std::wstring default_output;
    std::wstring default_input;
    Microsoft::WRL::ComPtr<IMMDevice> default_device;
    if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &default_device)))
        default_output = endpoint_id(default_device.Get());
    default_device.Reset();
    if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eCapture, eCommunications, &default_device)))
        default_input = endpoint_id(default_device.Get());

    std::vector<AudioDeviceInfo> devices;
    for (const auto flow : {eRender, eCapture}) {
        Microsoft::WRL::ComPtr<IMMDeviceCollection> collection;
        if (FAILED(enumerator->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, &collection))) continue;
        UINT count = 0;
        (void)collection->GetCount(&count);
        for (UINT index = 0; index < count; ++index) {
            Microsoft::WRL::ComPtr<IMMDevice> device;
            if (FAILED(collection->Item(index, &device))) continue;
            const auto wide_id = endpoint_id(device.Get());
            const auto name = endpoint_name(device.Get());
            if (wide_id.empty() || name.empty()) continue;
            const bool output = flow == eRender;
            devices.push_back({utf8(wide_id.c_str()), name,
                               output ? AudioDeviceKind::Output : AudioDeviceKind::Input,
                               wide_id == (output ? default_output : default_input)});
        }
    }
    return devices;
#endif
}

}  // namespace rabbitstudio
