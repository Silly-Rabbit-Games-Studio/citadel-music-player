#include "rabbitstudio/output/windows_media_foundation_recorder.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>

#if defined(_WIN32)
#define NOMINMAX
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <windows.h>
#include <wrl/client.h>
#endif

namespace rabbitstudio {

struct WindowsMediaFoundationRecorder::Impl {
#if defined(_WIN32)
    Microsoft::WRL::ComPtr<IMFSinkWriter> writer;
    DWORD stream_index{0};
    DWORD audio_stream_index{0};
    EncoderConfig config{};
    std::uint64_t last_timestamp_ns{0};
    bool has_timestamp{false};
    std::uint64_t last_audio_timestamp_ns{0};
    bool has_audio_timestamp{false};
    bool media_foundation_started{false};
    bool open{false};
#endif
};

namespace {

#if defined(_WIN32)

Error media_foundation_error(HRESULT result, std::string_view operation) {
    std::ostringstream message;
    message << "Media Foundation failed during " << operation << " (HRESULT 0x" << std::uppercase << std::hex
            << std::setfill('0') << std::setw(8) << static_cast<std::uint32_t>(result) << ")";
    return Error{ErrorCode::Unsupported, message.str()};
}

std::size_t frame_bytes(const EncoderConfig& config) {
    const auto pixels = static_cast<std::uint64_t>(config.width) * config.height;
    if (pixels > std::numeric_limits<std::size_t>::max() / 4u) {
        return 0;
    }
    return static_cast<std::size_t>(pixels * 4u);
}

#endif

}  // namespace

WindowsMediaFoundationRecorder::WindowsMediaFoundationRecorder() : impl_(std::make_unique<Impl>()) {}

WindowsMediaFoundationRecorder::~WindowsMediaFoundationRecorder() {
    (void)finish();
}

Result<void> WindowsMediaFoundationRecorder::open(const std::filesystem::path& path, const EncoderConfig& config) {
    if (path.empty()) {
        return Error{ErrorCode::InvalidArgument, "Recording path must not be empty"};
    }
    if (config.codec != VideoCodec::H264 || config.width == 0 || config.height == 0 ||
        config.frames_per_second == 0 || config.bitrate_kbps == 0) {
        return Error{ErrorCode::InvalidArgument, "Media Foundation requires H.264 and positive video settings"};
    }
    auto extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char character) {
        return static_cast<char>(std::tolower(character));
    });
    if (extension != ".mp4") {
        return Error{ErrorCode::InvalidArgument, "Media Foundation recording requires an .mp4 path"};
    }

#if !defined(_WIN32)
    (void)config;
    return Error{ErrorCode::Unsupported, "Media Foundation recording is only available on Windows"};
#else
    if (impl_->open) {
        return Error{ErrorCode::InvalidArgument, "Media Foundation recorder is already open"};
    }

    std::error_code error;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), error);
        if (error) {
            return Error{ErrorCode::Io, "Unable to create recording directory"};
        }
    }

    HRESULT result = MFStartup(MF_VERSION, MFSTARTUP_FULL);
    if (FAILED(result)) {
        return media_foundation_error(result, "startup");
    }
    impl_->media_foundation_started = true;

    Microsoft::WRL::ComPtr<IMFAttributes> attributes;
    result = MFCreateAttributes(&attributes, 2);
    if (SUCCEEDED(result)) {
        attributes->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, config.hardware_preferred ? TRUE : FALSE);
        attributes->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING, TRUE);
    }

    const auto wide_path = path.wstring();
    result = MFCreateSinkWriterFromURL(wide_path.c_str(), nullptr, attributes.Get(), &impl_->writer);
    if (FAILED(result)) {
        (void)finish();
        return media_foundation_error(result, "sink-writer creation");
    }

    Microsoft::WRL::ComPtr<IMFMediaType> output_type;
    result = MFCreateMediaType(&output_type);
    if (SUCCEEDED(result)) result = output_type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    if (SUCCEEDED(result)) result = output_type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
    if (SUCCEEDED(result)) result = output_type->SetUINT32(MF_MT_AVG_BITRATE, config.bitrate_kbps * 1000u);
    if (SUCCEEDED(result)) result = output_type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    if (SUCCEEDED(result)) result = MFSetAttributeSize(output_type.Get(), MF_MT_FRAME_SIZE, config.width, config.height);
    if (SUCCEEDED(result)) result = MFSetAttributeRatio(output_type.Get(), MF_MT_FRAME_RATE, config.frames_per_second, 1);
    if (SUCCEEDED(result)) result = MFSetAttributeRatio(output_type.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
    if (FAILED(result)) {
        (void)finish();
        return media_foundation_error(result, "output media type setup");
    }

    result = impl_->writer->AddStream(output_type.Get(), &impl_->stream_index);
    if (FAILED(result)) {
        (void)finish();
        return media_foundation_error(result, "stream creation");
    }

    Microsoft::WRL::ComPtr<IMFMediaType> input_type;
    result = MFCreateMediaType(&input_type);
    if (SUCCEEDED(result)) result = input_type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    if (SUCCEEDED(result)) result = input_type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_ARGB32);
    if (SUCCEEDED(result)) result = input_type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    if (SUCCEEDED(result)) result = MFSetAttributeSize(input_type.Get(), MF_MT_FRAME_SIZE, config.width, config.height);
    if (SUCCEEDED(result)) result = MFSetAttributeRatio(input_type.Get(), MF_MT_FRAME_RATE, config.frames_per_second, 1);
    if (SUCCEEDED(result)) result = MFSetAttributeRatio(input_type.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
    if (SUCCEEDED(result)) result = input_type->SetUINT32(MF_MT_DEFAULT_STRIDE, config.width * 4u);
    if (FAILED(result)) {
        (void)finish();
        return media_foundation_error(result, "input media type setup");
    }

    result = impl_->writer->SetInputMediaType(impl_->stream_index, input_type.Get(), nullptr);
    if (FAILED(result)) {
        (void)finish();
        return media_foundation_error(result, "input media type assignment");
    }

    Microsoft::WRL::ComPtr<IMFMediaType> audio_output_type;
    result = MFCreateMediaType(&audio_output_type);
    if (SUCCEEDED(result)) result = audio_output_type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    if (SUCCEEDED(result)) result = audio_output_type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_AAC);
    if (SUCCEEDED(result)) result = audio_output_type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000);
    if (SUCCEEDED(result)) result = audio_output_type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
    if (SUCCEEDED(result)) result = audio_output_type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 20000);
    if (SUCCEEDED(result)) result = audio_output_type->SetUINT32(MF_MT_AAC_AUDIO_PROFILE_LEVEL_INDICATION, 0x29);
    if (SUCCEEDED(result)) result = impl_->writer->AddStream(audio_output_type.Get(), &impl_->audio_stream_index);
    if (FAILED(result)) {
        (void)finish();
        return media_foundation_error(result, "audio stream creation");
    }

    Microsoft::WRL::ComPtr<IMFMediaType> audio_input_type;
    result = MFCreateMediaType(&audio_input_type);
    if (SUCCEEDED(result)) result = audio_input_type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    if (SUCCEEDED(result)) result = audio_input_type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float);
    if (SUCCEEDED(result)) result = audio_input_type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000);
    if (SUCCEEDED(result)) result = audio_input_type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
    if (SUCCEEDED(result)) result = audio_input_type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 32);
    if (SUCCEEDED(result)) result = audio_input_type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 8);
    if (SUCCEEDED(result)) result = audio_input_type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 384000);
    if (SUCCEEDED(result)) {
        result = impl_->writer->SetInputMediaType(impl_->audio_stream_index, audio_input_type.Get(), nullptr);
    }
    if (FAILED(result)) {
        (void)finish();
        return media_foundation_error(result, "audio input media type assignment");
    }
    result = impl_->writer->BeginWriting();
    if (FAILED(result)) {
        (void)finish();
        return media_foundation_error(result, "recording start");
    }

    impl_->config = config;
    impl_->last_timestamp_ns = 0;
    impl_->has_timestamp = false;
    impl_->last_audio_timestamp_ns = 0;
    impl_->has_audio_timestamp = false;
    impl_->open = true;
    return {};
#endif
}

Result<void> WindowsMediaFoundationRecorder::push_interleaved_audio(std::span<const float> samples,
                                                                    std::uint64_t timestamp_ns) {
#if !defined(_WIN32)
    (void)samples;
    (void)timestamp_ns;
    return Error{ErrorCode::Unsupported, "Media Foundation recording is only available on Windows"};
#else
    if (!impl_->open || impl_->writer == nullptr) {
        return Error{ErrorCode::Internal, "Media Foundation recorder is not open"};
    }
    if (samples.empty() || samples.size() % 2u != 0u) {
        return Error{ErrorCode::InvalidArgument, "Recorded audio must contain stereo interleaved samples"};
    }
    if (impl_->has_audio_timestamp && timestamp_ns <= impl_->last_audio_timestamp_ns) {
        return Error{ErrorCode::InvalidArgument, "Recording audio timestamps must be strictly increasing"};
    }

    const auto byte_count = samples.size_bytes();
    if (byte_count > std::numeric_limits<DWORD>::max()) {
        return Error{ErrorCode::InvalidArgument, "Recorded audio buffer is too large"};
    }
    Microsoft::WRL::ComPtr<IMFMediaBuffer> buffer;
    auto result = MFCreateMemoryBuffer(static_cast<DWORD>(byte_count), &buffer);
    if (FAILED(result)) return media_foundation_error(result, "audio buffer creation");
    BYTE* destination = nullptr;
    DWORD max_length = 0;
    DWORD current_length = 0;
    result = buffer->Lock(&destination, &max_length, &current_length);
    if (FAILED(result)) return media_foundation_error(result, "audio buffer lock");
    std::copy(samples.begin(), samples.end(), reinterpret_cast<float*>(destination));
    result = buffer->Unlock();
    if (FAILED(result)) return media_foundation_error(result, "audio buffer unlock");
    result = buffer->SetCurrentLength(static_cast<DWORD>(byte_count));
    if (FAILED(result)) return media_foundation_error(result, "audio buffer sizing");

    Microsoft::WRL::ComPtr<IMFSample> sample;
    result = MFCreateSample(&sample);
    if (SUCCEEDED(result)) result = sample->AddBuffer(buffer.Get());
    if (SUCCEEDED(result)) result = sample->SetSampleTime(static_cast<LONGLONG>(timestamp_ns / 100u));
    if (SUCCEEDED(result)) {
        const auto frames = samples.size() / 2u;
        result = sample->SetSampleDuration(static_cast<LONGLONG>(frames * 10000000ull / 48000ull));
    }
    if (SUCCEEDED(result)) result = impl_->writer->WriteSample(impl_->audio_stream_index, sample.Get());
    if (FAILED(result)) return media_foundation_error(result, "audio write");
    impl_->last_audio_timestamp_ns = timestamp_ns;
    impl_->has_audio_timestamp = true;
    return {};
#endif
}

Result<void> WindowsMediaFoundationRecorder::push_bgra_frame(std::span<const std::byte> pixels,
                                                              std::uint64_t timestamp_ns) {
#if !defined(_WIN32)
    (void)pixels;
    (void)timestamp_ns;
    return Error{ErrorCode::Unsupported, "Media Foundation recording is only available on Windows"};
#else
    if (!impl_->open || impl_->writer == nullptr) {
        return Error{ErrorCode::Internal, "Media Foundation recorder is not open"};
    }
    const auto required_bytes = frame_bytes(impl_->config);
    if (required_bytes == 0 || pixels.size() != required_bytes) {
        return Error{ErrorCode::InvalidArgument, "BGRA frame size does not match the recording configuration"};
    }
    if (impl_->has_timestamp && timestamp_ns <= impl_->last_timestamp_ns) {
        return Error{ErrorCode::InvalidArgument, "Recording frame timestamps must be strictly increasing"};
    }

    Microsoft::WRL::ComPtr<IMFMediaBuffer> buffer;
    auto result = MFCreateMemoryBuffer(static_cast<DWORD>(required_bytes), &buffer);
    if (FAILED(result)) return media_foundation_error(result, "frame buffer creation");

    BYTE* destination = nullptr;
    DWORD max_length = 0;
    DWORD current_length = 0;
    result = buffer->Lock(&destination, &max_length, &current_length);
    if (FAILED(result)) return media_foundation_error(result, "frame buffer lock");
    std::copy(pixels.begin(), pixels.end(), reinterpret_cast<std::byte*>(destination));
    result = buffer->Unlock();
    if (FAILED(result)) return media_foundation_error(result, "frame buffer unlock");
    result = buffer->SetCurrentLength(static_cast<DWORD>(required_bytes));
    if (FAILED(result)) return media_foundation_error(result, "frame buffer sizing");

    Microsoft::WRL::ComPtr<IMFSample> sample;
    result = MFCreateSample(&sample);
    if (SUCCEEDED(result)) result = sample->AddBuffer(buffer.Get());
    if (SUCCEEDED(result)) result = sample->SetSampleTime(static_cast<LONGLONG>(timestamp_ns / 100u));
    if (SUCCEEDED(result)) {
        const auto duration = 10000000ull / impl_->config.frames_per_second;
        result = sample->SetSampleDuration(static_cast<LONGLONG>(duration));
    }
    if (SUCCEEDED(result)) result = impl_->writer->WriteSample(impl_->stream_index, sample.Get());
    if (FAILED(result)) return media_foundation_error(result, "frame write");

    impl_->last_timestamp_ns = timestamp_ns;
    impl_->has_timestamp = true;
    return {};
#endif
}

Result<void> WindowsMediaFoundationRecorder::finish() {
#if !defined(_WIN32)
    return {};
#else
    if (impl_ == nullptr || !impl_->media_foundation_started) {
        return {};
    }

    HRESULT result = S_OK;
    if (impl_->writer != nullptr) {
        result = impl_->writer->Finalize();
        impl_->writer.Reset();
    }
    impl_->open = false;
    impl_->media_foundation_started = false;
    MFShutdown();
    if (FAILED(result)) {
        return media_foundation_error(result, "recording finalization");
    }
    return {};
#endif
}

}  // namespace rabbitstudio
