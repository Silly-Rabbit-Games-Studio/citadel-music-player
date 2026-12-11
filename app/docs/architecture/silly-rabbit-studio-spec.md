# Silly Rabbit Studio Product Specification

**Status:** Approved design baseline; implementation has not started.

**Date:** 2026-08-30

## 1. Product goal

Silly Rabbit Studio is a private, lightweight desktop studio for capturing a desktop, game, window, camera, microphone, and system audio; composing those inputs into scenes; recording locally; streaming live; uploading finished recordings; and optionally broadcasting to more than one service at once.

The product follows the familiar studio workflow made popular by [OBS Studio](https://github.com/obsproject/obs-studio), but it is a separate application with its own project format, account system, provider registry, and plugin API. OBS scene files and OBS plugins are not compatibility requirements.

The implementation baseline is C++20, CMake, Qt 6 Widgets without Qt WebEngine, GoogleTest for native tests, FFmpeg libraries for container and protocol support where licensing permits, and native operating-system APIs for capture, audio, permissions, and hardware encoding.

The application must support Windows, Linux, and macOS. The development order is Windows performance prototype, Linux adapters, macOS adapters, then cross-platform packaging and release validation.

## 2. Success criteria

The first release is successful when a user can:

1. Create and save a project with scenes, sources, audio settings, hotkeys, profiles, and output destinations.
2. Capture a screen, a window, a game, a camera, a microphone, and system audio through the supported platform adapters.
3. Preview and record a scene locally.
4. Sign into a supported streaming provider without giving Silly Rabbit Studio a provider password.
5. Stream live, upload finished recordings or clips, and use a generic RTMP destination.
6. Run the same project on Windows, Linux, and macOS with platform-specific capture and encoder adapters selected automatically.
7. See current CPU, RAM, dropped-frame, encoder, queue, and device-permission status in the application.

## 3. Resource contract

These are product targets for application overhead, measured on a documented reference machine. They are not guarantees for the game, browser, encoder hardware, graphics driver, or other processes.

| Mode | RAM target | CPU target | Required conditions |
|---|---:|---:|---|
| Idle, no preview | Under 150 MB resident set | 0-1% average | No active capture, encoder, or upload worker |
| Idle, preview open | Under 150 MB resident set | 0-2% average | Preview throttled when unchanged |
| Standard active workload | Under 400 MB resident set | Around 0-5% average | 1080p60, one desktop/game source, one webcam, one microphone, preview enabled, hardware encoding |
| Heavy or unsupported workload | Report actual usage | Report actual usage | 4K, software encoding, many sources, CPU filters, or unavailable hardware acceleration |

The application must not claim that it can keep every workload below 5% CPU. It must clearly explain when the selected source, filter, resolution, encoder, driver, or output makes that target unavailable.

The resource budget is enforced by a repeatable benchmark harness. Each build records idle RSS, active RSS, app CPU average, app CPU 95th percentile, GPU time, dropped frames, encoder latency, queue depth, and test conditions. A failed budget blocks release for that target platform until the cause is documented and either fixed or explicitly accepted for that workload.

## 4. Runtime principles

- Native C++20 core with a small native UI layer; no Electron and no embedded web browser in the main application.
- GPU-first path: capture texture or frame -> GPU compositor -> preview and encoder.
- Hardware encoding is the default when a supported hardware encoder is available.
- A recording and stream with identical format settings share one encoded frame path.
- Only sources in the active scene are running unless the user explicitly enables background activity.
- Preview frame rate adapts to workload and pauses or reduces refresh when minimized or unchanged.
- Queues are bounded. The runtime drops old preview frames rather than allowing unbounded memory growth.
- Uploads, authentication, provider requests, and cloud sync run outside the capture and encode timing path.
- A failed optional source degrades that source and explains the failure; it does not crash the studio.
- Every expensive feature has a visible enable/disable state and a measurable cost.

## 5. High-level architecture

```text
Platform adapters
  -> Capture providers -> GPU compositor -> Preview surface
                                      -> Encoder backend -> Recording muxer
                                                        -> Streaming outputs
                                                        -> Upload workers

Studio UI <-> Studio Core <-> Project storage
                      <-> Audio engine
                      <-> Provider/auth service
                      <-> Performance monitor
                      <-> Plugin host
```

### 5.1 Components

**Studio UI**

Native scene/source editor, preview, audio mixer, output controls, provider sign-in, settings, diagnostics, and performance panels. UI code must not own capture threads or block on network operations.

**Studio Core**

Owns lifecycle, scene graph, source activation, profiles, transitions, hotkeys, state changes, error propagation, and clean shutdown.

**Capture providers**

Expose desktop, window, game, camera, microphone, system-audio, and media-file inputs through stable interfaces. Platform-specific code is isolated here.

**GPU compositor**

Composes active sources using GPU textures, transforms, cropping, masks, opacity, color conversion, and transitions. CPU readback is forbidden on the normal path.

**Audio engine**

Maintains one clocked audio graph with microphone, system audio, media, monitoring, per-source volume, mute, gain, meters, sync offsets, and output buses.

**Output engine**

Coordinates encoder backends, recording muxers, stream sessions, replay buffer, reconnect behavior, bounded queues, and output diagnostics.

**Project storage**

Reads and writes the private `.rabbitstudio` project package. It performs schema validation, atomic saves, backups, migrations, and path portability checks.

**Provider/auth service**

Owns provider metadata, OAuth/device authorization, stream-key entry, token vault access, provider capability checks, upload jobs, and multi-output orchestration.

**Plugin host**

Loads signed, versioned, sandboxed extensions only when requested. Plugins cannot access account tokens or arbitrary files unless the user grants a capability.

**Performance monitor**

Collects resource metrics without allocating in the hot capture path and exposes both the compact status strip and a detailed diagnostics report.

## 6. Core interfaces

The first implementation will define these portable contracts in `src/core/include/rabbitstudio/`:

```cpp
struct FrameDescriptor {
    uint32_t width;
    uint32_t height;
    PixelFormat format;
    ColorSpace color_space;
    uint64_t timestamp_ns;
};

class ICaptureSource {
public:
    virtual ~ICaptureSource() = default;
    virtual SourceId id() const = 0;
    virtual Result<void> start(const CaptureConfig&) = 0;
    virtual Result<void> stop() = 0;
    virtual SourceStatus status() const = 0;
    virtual FrameLease acquire_frame() = 0;
};

class IAudioSource {
public:
    virtual ~IAudioSource() = default;
    virtual Result<void> start(const AudioConfig&) = 0;
    virtual Result<void> stop() = 0;
    virtual AudioBlock acquire_block() = 0;
};

class IEncoderBackend {
public:
    virtual ~IEncoderBackend() = default;
    virtual std::vector<EncoderOption> enumerate() const = 0;
    virtual Result<void> open(const EncoderConfig&) = 0;
    virtual Result<EncodedPacket> encode(const VideoFrame&) = 0;
    virtual Result<void> flush(PacketSink&) = 0;
    virtual void close() noexcept = 0;
};

class IOutputTarget {
public:
    virtual ~IOutputTarget() = default;
    virtual Result<void> open(const OutputConfig&) = 0;
    virtual Result<void> push(const EncodedPacket&) = 0;
    virtual Result<void> finish() = 0;
};
```

The interfaces use result values and structured diagnostics instead of exceptions crossing thread or plugin boundaries. `FrameLease` and `AudioBlock` are bounded-pool objects; ownership must be released before the corresponding queue slot is reused.

## 7. Scenes, sources, profiles, and project files

The private project format is a versioned directory with a manifest and human-readable JSON state:

```text
MyStream.rabbitstudio/
  manifest.json
  scenes.json
  profiles/
    1080p60.json
  hotkeys.json
  providers.json
  assets/
  backups/
```

The manifest contains a schema version, product version, project ID, display name, creation time, modified time, and referenced asset paths. Provider tokens are never stored in the project package. Device identifiers are stored as best-effort stable IDs with a user-visible fallback name.

Each source includes a stable ID, type, enabled state, transform, crop, visibility, z-order, source configuration, and optional filter chain. Each scene contains only source references and layout state. A profile contains video, audio, encoder, recording, streaming, and replay settings. Migrations must preserve unknown fields when possible and must create a backup before rewriting a prior version.

The default save operation is atomic: write to a temporary sibling package, validate it, replace the manifest, then retain the previous valid package in `backups/`.

## 8. Capture and audio support

### Windows

- Desktop/window capture through Windows Graphics Capture with Desktop Duplication fallback.
- Game capture through a separately isolated provider with a clear permission and compatibility status.
- Camera through Media Foundation.
- Microphone and system loopback through WASAPI.
- Hardware encoding through Media Foundation and vendor backends exposed behind `IEncoderBackend`.

### Linux

- Wayland desktop/window capture through the PipeWire ScreenCast portal.
- X11 fallback through XComposite/XShm where available.
- Camera through V4L2 or PipeWire.
- Microphone and system audio through PipeWire, with PulseAudio compatibility where required.
- Hardware encoding through the detected VA-API or vendor backend.

### macOS

- Desktop/window capture through ScreenCaptureKit.
- Camera through AVFoundation/CoreMediaIO.
- Microphone and system audio through Core Audio, with the required system-audio permission flow.
- Hardware encoding through VideoToolbox.

Each provider reports permission required, device unavailable, driver unsupported, frame stalled, or running. The UI provides the exact permission action for the current operating system.

## 9. Video, audio, recording, and replay

The first output profiles are:

- 1080p60 hardware-encoded H.264/AAC for maximum provider compatibility.
- 1080p60 hardware-encoded HEVC where the selected output supports it.
- Local recording to MKV by default, with safe remux to MP4 after a successful close.
- Generic RTMP/RTMPS destination with URL, stream key, bitrate, keyframe interval, and reconnect policy.
- Local replay buffer using a bounded rolling file or packet ring with an explicit maximum duration and storage budget.

Recording and live streaming share the rendered frame and, when settings match, the encoded packet. A different stream bitrate or codec creates a second encoder only after the performance monitor confirms available capacity.

Audio defaults to one microphone bus and one system-audio bus, with per-source mute, gain, monitoring mode, meters, sync offset, and a master bus. Audio processing uses fixed-size blocks and avoids heap allocation in the callback.

## 10. Provider accounts and the platform registry

The product has two account classes:

**Rabbit Account**

Optional product-owned account for syncing scenes, profiles, settings, optional encrypted project backups, and device registration. Video files are not uploaded by default.

**Provider accounts**

Separate sign-ins for Twitch, YouTube, Kick, SOOP, TikTok LIVE, Rumble, CHZZK, OpenREC, Rooter, X, Vaughn Live, YouNow, NimoTV, LOCO, LANG LIVE, ON Live, Picarto, Bigo Live, Douyu, Zhanqi, Huya, YY, Bilibili, 17LIVE, MixChannel, Piczel, and other verified services. OAuth or a provider stream key is used where supported. Provider passwords are never collected or stored by the application.

The registry records:

```json
{
  "id": "twitch",
  "name": "Twitch",
  "canonical_url": "https://www.twitch.tv",
  "status": "active",
  "verified_on": "2026-08-30",
  "auth": ["oauth2"],
  "capabilities": ["live", "upload", "multi_output"],
  "requires_external_browser": true,
  "region_notes": []
}
```

The registry is not a guarantee that a provider offers a public broadcast API. Before a connector is released, it must pass a provider-specific authorization, stream start, stop, reconnect, token revocation, and failure-reporting test. A generic RTMP/RTMPS output remains available for services that provide a server URL and key but do not have an approved connector.

### Registry decisions from the 2026-08-30 audit

**Current service candidates:** Twitch, YouTube Live, Kick, SOOP, TikTok LIVE, Rumble, CHZZK, OpenREC, Rooter, X Live, Vaughn Live, YouNow, NimoTV, LOCO, LANG LIVE, ON Live, Picarto, Bigo Live, Douyu, Zhanqi, Huya, YY, Bilibili Live, 17LIVE, MixChannel, and Piczel.

**Current services requiring separate connector capability validation:** SteamTV, BLAST.tv, FACEIT Watch, Likee, Douyin, AbemaTV, Niconico, and Mirrativ.

**Merged or sunset:** SOOP Global is merged into the current SOOP service; V LIVE is unified with Weverse; NaverTV remains accessible but has an official September 30, 2026 shutdown date and is excluded from the long-term connector backlog.

**Removed from the active backlog:** DLive, Trovo, KakaoTV, Caffeine, Mildom, Voot, Rheo, Mixer, Booyah, PandaTV, MLG.tv, Smashcast, stream.me, Play2Live, KingKong, EGame, Nonolive, StreamCraft, CubeTV, Azubu, Hitbox, Periscope, LINE LIVE, Glimesh, Brime, VIMM, the old Noice live-streaming service, Longzhu, cc163, huajiao, Garena Live, Quanmin, and Huomao. These are closed, redirected, unrelated to the former platform, parked, or lack reliable current creator-streaming evidence.

The audit is based on the current platform pages and official notices, including the [DLive closure announcement](https://community.dlive.tv/important-announcement-dlive-platform-closure/), [SOOP integration notice](https://sooplive.helpshift.com/hc/en/3-soop/faq/106-soop-service-integration-notice-jan-2026/), and [NaverTV shutdown notice](https://help.naver.com/service/17223/contents/22572).

## 11. Authentication, privacy, and security

- Use the system browser for OAuth rather than embedding a browser in the studio.
- Use loopback redirect or provider device flow, depending on the provider.
- Store refresh tokens only in the operating system credential store: Windows Credential Manager/DPAPI, macOS Keychain, or Linux Secret Service/KWallet integration.
- Keep account and upload workers in a separate process boundary from capture where practical.
- Redact stream keys, authorization codes, file paths marked private, and account identifiers from logs.
- Let users disconnect a provider and revoke local credentials from the account panel.
- Default cloud sync to metadata and project state; require a separate opt-in for media backup.
- Keep a local-only mode that never signs in and never contacts Rabbit services.

## 12. UI requirements

The main window has five compact areas:

1. Scene list and scene collection controls.
2. GPU-backed preview canvas.
3. Source list with visibility, lock, order, and quick properties.
4. Audio mixer with meters and mute/monitor controls.
5. Output/status strip showing record, stream, replay, provider, dropped frames, CPU, RAM, and encoder state.

Advanced panels are opened on demand so idle memory stays low. A “Low resource mode” disables preview animation, reduces meter refresh, pauses hidden sources, and caps diagnostics polling without changing saved project content.

## 13. Extensibility

Plugins are versioned packages with a manifest declaring API version, platform, capabilities, memory budget, and requested permissions. The initial plugin API supports source providers, audio filters, video filters, output targets, panels, and hotkey commands.

Plugins communicate with the host through a C ABI or stable message interface, not private C++ headers. The host validates the manifest, loads only compatible versions, and disables a plugin after repeated crashes or resource-budget violations. A plugin cannot receive provider tokens or upload data unless its manifest explicitly requests the capability and the user grants it.

The first release will ship a built-in provider and filter set; third-party plugin installation is enabled only after the host crash boundary and permission model are tested.

## 14. Verification gates

Every milestone requires:

- Unit tests for serialization, scheduling, ring buffers, timing, provider state machines, and error mapping.
- Headless boot and clean shutdown on each supported platform.
- A capture/compositor/encoder smoke test using a synthetic source.
- A real device test for at least one display, camera, microphone, and system-audio path per platform.
- A recording open/write/close/remux test and damaged-interruption recovery test.
- A provider test with a mock OAuth server and a real sandbox or test stream where the provider supplies one.
- Two-output testing for shared and divergent encoder settings.
- Resource benchmark results for idle, preview, standard active, and intentionally heavy workloads.
- No claim of cross-platform or online readiness until the corresponding live smoke test passes.

## 15. Delivery milestones

**Milestone A: Foundation and measurement**

Build system, portable types, diagnostics, resource monitor, synthetic frame/audio sources, benchmark harness, and an empty native window.

**Milestone B: Windows vertical slice**

One desktop capture source, one camera, one microphone, one system-audio source, GPU preview, hardware-encoded local recording, project save/load, and resource status.

**Milestone C: Creator workflow**

Multiple scenes and sources, transitions, mixer, filters, hotkeys, profiles, replay buffer, generic RTMP, provider OAuth, live output, upload worker, and multi-output.

**Milestone D: Linux support**

PipeWire portal/X11 capture, PipeWire audio, V4L2 camera path, VA-API encoder path, permissions, packaging, and the same verification suite.

**Milestone E: macOS support**

ScreenCaptureKit capture, AVFoundation/CoreMediaIO camera, Core Audio, VideoToolbox, permissions, packaging, and the same verification suite.

**Milestone F: Extensibility and release hardening**

Plugin host, crash boundary, provider registry refresh, migration tests, signed packages, update channel, privacy review, accessibility review, and release acceptance.

## 16. Release definition

The first public build must have a clean install and uninstall path, clear permission prompts, recoverable project saves, no credential leakage in logs, a working local-only mode, at least one tested streaming provider, generic RTMP, hardware encoding on the reference GPU, and published benchmark results for Windows, Linux, and macOS.

The 0-5% CPU and under-400 MB active targets are reported with the exact hardware, resolution, sources, encoder, filters, and outputs used. The release notes must identify workloads that exceed those targets instead of hiding them.
