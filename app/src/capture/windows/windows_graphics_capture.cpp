#include "rabbitstudio/capture/windows_adapters.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <string>

#if defined(_WIN32)
#define NOMINMAX
#include <d3d11.h>
#include <dxgi.h>
#include <windows.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <wrl/client.h>

#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#endif

namespace rabbitstudio {

struct WindowsGraphicsCaptureSource::Impl {
#if defined(_WIN32)
    template <typename T>
    using ComPtr = Microsoft::WRL::ComPtr<T>;
    using CaptureItem = winrt::Windows::Graphics::Capture::GraphicsCaptureItem;
    using CaptureFramePool = winrt::Windows::Graphics::Capture::Direct3D11CaptureFramePool;
    using CaptureSession = winrt::Windows::Graphics::Capture::GraphicsCaptureSession;

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11Texture2D> latest_texture;
    ComPtr<ID3D11Texture2D> staging_texture;
    CaptureItem item{nullptr};
    CaptureFramePool frame_pool{nullptr};
    CaptureSession session{nullptr};
    winrt::event_token frame_arrived{};
    std::mutex mutex;
    std::uint64_t latest_timestamp_ns{0};
    bool frame_ready{false};
#endif
};

namespace {

std::size_t required_frame_bytes(const CaptureConfig& config) noexcept {
    return static_cast<std::size_t>(config.width) * config.height * 4u;
}

#if defined(_WIN32)

std::string hresult_message(const winrt::hresult_error& error, std::string_view stage) {
    std::ostringstream stream;
    stream << "Windows Graphics Capture failed at " << stage << " (HRESULT 0x"
           << std::uppercase << std::hex << std::setfill('0') << std::setw(8)
           << static_cast<std::uint32_t>(error.code().value) << "): "
           << winrt::to_string(error.message());
    return stream.str();
}

WindowsGraphicsCaptureSource::Impl::CaptureItem capture_primary_monitor() {
    const auto monitor = MonitorFromWindow(GetDesktopWindow(), MONITOR_DEFAULTTOPRIMARY);
    if (monitor == nullptr) {
        throw winrt::hresult_error(E_FAIL);
    }

    auto factory = winrt::get_activation_factory<
        WindowsGraphicsCaptureSource::Impl::CaptureItem, IGraphicsCaptureItemInterop>();
    auto interop = factory.as<IGraphicsCaptureItemInterop>();

    WindowsGraphicsCaptureSource::Impl::CaptureItem item{nullptr};
    winrt::check_hresult(interop->CreateForMonitor(
        monitor,
        winrt::guid_of<WindowsGraphicsCaptureSource::Impl::CaptureItem>(),
        winrt::put_abi(item)));
    return item;
}

WindowsGraphicsCaptureSource::Impl::CaptureItem capture_window(std::uint64_t native_id) {
    const auto window = reinterpret_cast<HWND>(static_cast<std::uintptr_t>(native_id));
    if (window == nullptr || !IsWindow(window)) {
        throw winrt::hresult_error(E_INVALIDARG);
    }

    auto factory = winrt::get_activation_factory<
        WindowsGraphicsCaptureSource::Impl::CaptureItem, IGraphicsCaptureItemInterop>();
    auto interop = factory.as<IGraphicsCaptureItemInterop>();
    WindowsGraphicsCaptureSource::Impl::CaptureItem item{nullptr};
    winrt::check_hresult(interop->CreateForWindow(
        window,
        winrt::guid_of<WindowsGraphicsCaptureSource::Impl::CaptureItem>(),
        winrt::put_abi(item)));
    return item;
}

winrt::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice wrap_device(
    const Microsoft::WRL::ComPtr<ID3D11Device>& device) {
    Microsoft::WRL::ComPtr<IDXGIDevice> dxgi_device;
    if (FAILED(device.As(&dxgi_device))) {
        throw winrt::hresult_error(E_NOINTERFACE);
    }

    Microsoft::WRL::ComPtr<::IInspectable> inspectable;
    winrt::check_hresult(CreateDirect3D11DeviceFromDXGIDevice(
        dxgi_device.Get(), inspectable.GetAddressOf()));
    auto projected_inspectable = winrt::Windows::Foundation::IInspectable{
        inspectable.Detach(), winrt::take_ownership_from_abi};
    return projected_inspectable.as<
        winrt::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice>();
}

void ensure_staging_texture(WindowsGraphicsCaptureSource::Impl& impl, ID3D11Texture2D* texture) {
    D3D11_TEXTURE2D_DESC source_desc{};
    texture->GetDesc(&source_desc);
    if (source_desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM ||
        source_desc.Width == 0 || source_desc.Height == 0) {
        throw winrt::hresult_error(E_INVALIDARG);
    }

    if (impl.staging_texture != nullptr) {
        D3D11_TEXTURE2D_DESC current_desc{};
        impl.staging_texture->GetDesc(&current_desc);
        if (current_desc.Width == source_desc.Width && current_desc.Height == source_desc.Height) {
            return;
        }
        impl.staging_texture.Reset();
    }

    D3D11_TEXTURE2D_DESC staging_desc = source_desc;
    staging_desc.Usage = D3D11_USAGE_STAGING;
    staging_desc.BindFlags = 0;
    staging_desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    staging_desc.MiscFlags = 0;
    winrt::check_hresult(impl.device->CreateTexture2D(&staging_desc, nullptr, &impl.staging_texture));
}

void handle_frame_arrived(
    WindowsGraphicsCaptureSource::Impl& impl,
    WindowsGraphicsCaptureSource::Impl::CaptureFramePool const& frame_pool) {
    try {
        auto frame = frame_pool.TryGetNextFrame();
        if (frame == nullptr) {
            return;
        }

        auto access = frame.Surface().as<
            ::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        winrt::check_hresult(access->GetInterface(
            winrt::guid_of<ID3D11Texture2D>(), reinterpret_cast<void**>(texture.GetAddressOf())));

        std::scoped_lock lock(impl.mutex);
        impl.latest_texture = std::move(texture);
        impl.latest_timestamp_ns = static_cast<std::uint64_t>(frame.SystemRelativeTime().count()) * 100u;
        impl.frame_ready = true;
    } catch (const winrt::hresult_error&) {
        // The consumer observes a stalled source when no usable frame arrives.
    }
}

#endif

}  // namespace

WindowsGraphicsCaptureSource::WindowsGraphicsCaptureSource(FramePool& pool) noexcept : pool_(pool) {}

WindowsGraphicsCaptureSource::~WindowsGraphicsCaptureSource() {
    (void)stop();
}

Result<void> WindowsGraphicsCaptureSource::set_target(CaptureTarget target) {
    if (status_.kind == SourceStatusKind::Running) {
        return Error{ErrorCode::InvalidArgument, "Capture target cannot change while capture is running"};
    }
    if (target.kind == CaptureTargetKind::Window && target.native_id == 0) {
        return Error{ErrorCode::InvalidArgument, "Window capture requires a valid native window id"};
    }
    target_ = target;
    return {};
}

Result<void> WindowsGraphicsCaptureSource::start(const CaptureConfig& config) {
    if (config.width == 0 || config.height == 0 || config.frames_per_second == 0 ||
        config.format != PixelFormat::Bgra8) {
        status_ = {SourceStatusKind::Stopped,
                   "Windows Graphics Capture requires positive BGRA8 dimensions and frame rate"};
        return Error{ErrorCode::InvalidArgument, status_.message};
    }
    if (required_frame_bytes(config) > pool_.bytes_per_slot()) {
        status_ = {SourceStatusKind::Stopped, "Frame pool slot is smaller than the display capture frame"};
        return Error{ErrorCode::InvalidArgument, status_.message};
    }

#if !defined(_WIN32)
    (void)config;
    status_ = {SourceStatusKind::DriverUnsupported, "Windows Graphics Capture is only available on Windows"};
    return Error{ErrorCode::Unsupported, status_.message};
#else
    std::string_view stage = "support check";
    try {
        if (!winrt::Windows::Graphics::Capture::GraphicsCaptureSession::IsSupported()) {
            status_ = {SourceStatusKind::DriverUnsupported,
                       "Windows Graphics Capture is not supported by this Windows installation"};
            return Error{ErrorCode::Unsupported, status_.message};
        }

        UINT creation_flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
        D3D_FEATURE_LEVEL feature_level{};
        const D3D_FEATURE_LEVEL requested_levels[] = {
            D3D_FEATURE_LEVEL_11_1,
            D3D_FEATURE_LEVEL_11_0,
            D3D_FEATURE_LEVEL_10_1,
        };

        auto impl = std::make_unique<Impl>();
        stage = "D3D11 device creation";
        winrt::check_hresult(D3D11CreateDevice(
            nullptr,
            D3D_DRIVER_TYPE_HARDWARE,
            nullptr,
            creation_flags,
            requested_levels,
            ARRAYSIZE(requested_levels),
            D3D11_SDK_VERSION,
            &impl->device,
            &feature_level,
            &impl->context));

        stage = "capture item selection";
        if (target_.kind == CaptureTargetKind::PrimaryDisplay) {
            impl->item = capture_primary_monitor();
        } else {
            auto native_id = target_.native_id;
            if (target_.kind == CaptureTargetKind::ForegroundWindow) {
                native_id = static_cast<std::uint64_t>(
                    reinterpret_cast<std::uintptr_t>(GetForegroundWindow()));
            }
            impl->item = capture_window(native_id);
        }
        const auto size = winrt::Windows::Graphics::SizeInt32{
            static_cast<std::int32_t>(config.width), static_cast<std::int32_t>(config.height)};
        stage = "capture frame pool creation";
        impl->frame_pool = Impl::CaptureFramePool::CreateFreeThreaded(
            wrap_device(impl->device),
            winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
            3,
            size);
        stage = "capture frame callback registration";
        impl->frame_arrived = impl->frame_pool.FrameArrived(
            [&impl_ref = *impl](Impl::CaptureFramePool const& frame_pool, winrt::Windows::Foundation::IInspectable const&) {
                handle_frame_arrived(impl_ref, frame_pool);
            });
        stage = "capture session creation";
        impl->session = impl->frame_pool.CreateCaptureSession(impl->item);
        impl->session.IsCursorCaptureEnabled(false);
        stage = "capture session start";
        impl->session.StartCapture();
        impl_ = std::move(impl);
        config_ = config;
        status_ = {SourceStatusKind::Running, "Windows Graphics Capture is running"};
        return {};
    } catch (const winrt::hresult_error& error) {
        impl_.reset();
        status_ = {SourceStatusKind::DeviceUnavailable, hresult_message(error, stage)};
        return Error{ErrorCode::Unsupported, status_.message};
    } catch (const std::exception& error) {
        impl_.reset();
        status_ = {SourceStatusKind::DeviceUnavailable, error.what()};
        return Error{ErrorCode::Internal, status_.message};
    }
#endif
}

Result<void> WindowsGraphicsCaptureSource::stop() {
#if defined(_WIN32)
    if (impl_ != nullptr) {
        try {
            std::scoped_lock lock(impl_->mutex);
            if (impl_->frame_pool != nullptr && impl_->frame_arrived.value != 0) {
                impl_->frame_pool.FrameArrived(impl_->frame_arrived);
            }
            if (impl_->session != nullptr) {
                impl_->session.Close();
            }
            if (impl_->frame_pool != nullptr) {
                impl_->frame_pool.Close();
            }
        } catch (const winrt::hresult_error&) {
            // Stopping remains best effort; the source still transitions to Stopped.
        }
        impl_.reset();
    }
#else
    impl_.reset();
#endif
    status_ = {SourceStatusKind::Stopped, "Windows Graphics Capture stopped"};
    return {};
}

std::optional<CapturedFrame> WindowsGraphicsCaptureSource::acquire_frame() {
#if !defined(_WIN32)
    return std::nullopt;
#else
    if (impl_ == nullptr || status_.kind != SourceStatusKind::Running) {
        return std::nullopt;
    }

    auto lease = pool_.acquire();
    if (!lease.valid()) {
        status_ = {SourceStatusKind::Degraded, "Frame pool exhausted"};
        return std::nullopt;
    }

    std::scoped_lock lock(impl_->mutex);
    if (!impl_->frame_ready || impl_->latest_texture == nullptr) {
        return std::nullopt;
    }

    try {
        ensure_staging_texture(*impl_, impl_->latest_texture.Get());
        impl_->context->CopyResource(impl_->staging_texture.Get(), impl_->latest_texture.Get());
        impl_->context->Flush();

        D3D11_MAPPED_SUBRESOURCE mapped{};
        winrt::check_hresult(impl_->context->Map(
            impl_->staging_texture.Get(), 0, D3D11_MAP_READ, 0, &mapped));
        const auto row_bytes = static_cast<std::size_t>(config_.width) * 4u;
        const auto copy_height = static_cast<std::size_t>(config_.height);
        auto destination = lease.bytes();
        for (std::size_t row = 0; row < copy_height; ++row) {
            std::memcpy(destination.data() + row * row_bytes,
                        static_cast<const std::byte*>(mapped.pData) + row * mapped.RowPitch,
                        row_bytes);
        }
        impl_->context->Unmap(impl_->staging_texture.Get(), 0);

        const auto timestamp = impl_->latest_timestamp_ns;
        impl_->latest_texture.Reset();
        impl_->frame_ready = false;
        status_ = {SourceStatusKind::Running, "Windows Graphics Capture is running"};
        return CapturedFrame{FrameDescriptor{config_.width, config_.height, config_.format, timestamp},
                             std::move(lease)};
    } catch (const winrt::hresult_error&) {
        status_ = {SourceStatusKind::Degraded, "Windows Graphics Capture could not read the latest frame"};
        return std::nullopt;
    }
#endif
}

}  // namespace rabbitstudio
