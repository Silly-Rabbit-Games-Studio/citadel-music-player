#include "rabbitstudio/audio/wasapi_capture.hpp"

#include <algorithm>
#include <cmath>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <audioclient.h>
#include <ksmedia.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#endif

namespace rabbitstudio {

namespace {
#if defined(_WIN32)
std::wstring utf16(std::string_view text) {
    if (text.empty()) return {};
    const auto size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (size <= 0) return {};
    std::wstring value(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), value.data(), size);
    return value;
}
#endif
}  // namespace

AudioActivity measure_audio_activity(std::span<const float> samples) noexcept {
    AudioActivity result;
    if (samples.empty()) return result;
    double sum = 0.0;
    for (const auto sample : samples) {
        const auto magnitude = std::abs(sample);
        result.peak = std::max(result.peak, magnitude);
        sum += static_cast<double>(sample) * sample;
    }
    result.rms = static_cast<float>(std::sqrt(sum / static_cast<double>(samples.size())));
    result.silent = result.peak < 0.0001F;
    return result;
}

struct WindowsWasapiCapture::Impl {
#if defined(_WIN32)
    Microsoft::WRL::ComPtr<IAudioClient> client;
    Microsoft::WRL::ComPtr<IAudioCaptureClient> capture;
    WAVEFORMATEX* format{nullptr};
    bool owns_com{false};
#endif
    bool active{false};
};

WindowsWasapiCapture::WindowsWasapiCapture() : impl_(std::make_unique<Impl>()) {}

WindowsWasapiCapture::~WindowsWasapiCapture() {
    (void)close();
}

Result<void> WindowsWasapiCapture::open_default(AudioDeviceKind kind) {
    return open_device(kind, {});
}

Result<void> WindowsWasapiCapture::open_device(AudioDeviceKind kind, std::string_view device_id) {
#if !defined(_WIN32)
    (void)kind;
    (void)device_id;
    return Error{ErrorCode::Unsupported, "WASAPI capture is only available on Windows"};
#else
    (void)close();
    const auto initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    impl_->owns_com = SUCCEEDED(initialized);
    if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE) {
        return Error{ErrorCode::Internal, "Unable to initialize WASAPI"};
    }

    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator;
    Microsoft::WRL::ComPtr<IMMDevice> device;
    auto result = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                   IID_PPV_ARGS(&enumerator));
    const auto flow = kind == AudioDeviceKind::Output ? eRender : eCapture;
    const auto role = kind == AudioDeviceKind::Output ? eConsole : eCommunications;
    if (SUCCEEDED(result) && device_id.empty()) {
        result = enumerator->GetDefaultAudioEndpoint(flow, role, &device);
    } else if (SUCCEEDED(result)) {
        const auto wide_id = utf16(device_id);
        result = wide_id.empty() ? E_INVALIDARG : enumerator->GetDevice(wide_id.c_str(), &device);
    }
    if (SUCCEEDED(result)) {
        result = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                                  reinterpret_cast<void**>(impl_->client.GetAddressOf()));
    }
    if (SUCCEEDED(result)) result = impl_->client->GetMixFormat(&impl_->format);
    const DWORD flags = kind == AudioDeviceKind::Output ? AUDCLNT_STREAMFLAGS_LOOPBACK : 0;
    if (SUCCEEDED(result)) {
        result = impl_->client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 0, 0, impl_->format, nullptr);
    }
    if (SUCCEEDED(result)) result = impl_->client->GetService(IID_PPV_ARGS(&impl_->capture));
    if (SUCCEEDED(result)) result = impl_->client->Start();
    // Release these before close(): close() may CoUninitialize, and releasing COM
    // objects after that crashes (seen when there is no default audio device).
    device.Reset();
    enumerator.Reset();
    if (FAILED(result)) {
        (void)close();
        return Error{ErrorCode::Io, "Unable to start the selected Windows audio device"};
    }
    impl_->active = true;
    return {};
#endif
}

Result<void> WindowsWasapiCapture::close() {
#if defined(_WIN32)
    if (impl_->client && impl_->active) (void)impl_->client->Stop();
    impl_->capture.Reset();
    impl_->client.Reset();
    if (impl_->format != nullptr) {
        CoTaskMemFree(impl_->format);
        impl_->format = nullptr;
    }
    impl_->active = false;
    if (impl_->owns_com) {
        CoUninitialize();
        impl_->owns_com = false;
    }
#else
    impl_->active = false;
#endif
    return {};
}

Result<AudioCaptureChunk> WindowsWasapiCapture::read_available() {
#if !defined(_WIN32)
    return Error{ErrorCode::Unsupported, "WASAPI capture is only available on Windows"};
#else
    if (!impl_->active || !impl_->capture || impl_->format == nullptr) {
        return Error{ErrorCode::Internal, "WASAPI capture is not active"};
    }
    AudioCaptureChunk chunk;
    chunk.sample_rate = impl_->format->nSamplesPerSec;
    chunk.channels = impl_->format->nChannels;

    UINT32 frames = 0;
    auto result = impl_->capture->GetNextPacketSize(&frames);
    if (FAILED(result)) return Error{ErrorCode::Io, "Unable to inspect Windows audio samples"};
    if (frames == 0) return chunk;

    BYTE* data = nullptr;
    DWORD flags = 0;
    UINT64 device_position = 0;
    UINT64 qpc_position = 0;
    result = impl_->capture->GetBuffer(&data, &frames, &flags, &device_position, &qpc_position);
    if (FAILED(result)) return Error{ErrorCode::Io, "Unable to read Windows audio samples"};
    chunk.timestamp_ns = qpc_position * 100u;
    const auto sample_count = static_cast<std::size_t>(frames) * chunk.channels;
    chunk.samples.resize(sample_count, 0.0F);

    bool is_float = impl_->format->wFormatTag == WAVE_FORMAT_IEEE_FLOAT;
    bool is_pcm = impl_->format->wFormatTag == WAVE_FORMAT_PCM;
    if (impl_->format->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        const auto* extended = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(impl_->format);
        is_float = IsEqualGUID(extended->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
        is_pcm = IsEqualGUID(extended->SubFormat, KSDATAFORMAT_SUBTYPE_PCM);
    }

    if ((flags & AUDCLNT_BUFFERFLAGS_SILENT) == 0) {
        if (is_float && impl_->format->wBitsPerSample == 32) {
            const auto* source = reinterpret_cast<const float*>(data);
            std::copy_n(source, sample_count, chunk.samples.begin());
        } else if (is_pcm && impl_->format->wBitsPerSample == 16) {
            const auto* source = reinterpret_cast<const std::int16_t*>(data);
            for (std::size_t index = 0; index < sample_count; ++index)
                chunk.samples[index] = static_cast<float>(source[index]) / 32768.0F;
        } else if (is_pcm && impl_->format->wBitsPerSample == 32) {
            const auto* source = reinterpret_cast<const std::int32_t*>(data);
            for (std::size_t index = 0; index < sample_count; ++index)
                chunk.samples[index] = static_cast<float>(source[index] / 2147483648.0);
        } else {
            (void)impl_->capture->ReleaseBuffer(frames);
            return Error{ErrorCode::Unsupported, "The selected Windows audio sample format is not supported"};
        }
    }
    result = impl_->capture->ReleaseBuffer(frames);
    if (FAILED(result)) return Error{ErrorCode::Io, "Unable to release Windows audio samples"};
    return chunk;
#endif
}

bool WindowsWasapiCapture::active() const noexcept {
    return impl_->active;
}

}  // namespace rabbitstudio
