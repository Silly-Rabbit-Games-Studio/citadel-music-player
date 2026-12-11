# Silly Rabbit Studio Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a private, low-resource, cross-platform desktop studio that captures, composes, records, streams, uploads, and manages provider accounts while targeting under 150 MB idle RAM, under 400 MB active RAM, and around 0-5% average application CPU for the defined 1080p60 hardware-encoding workload.

**Architecture:** A C++20 core owns bounded capture, audio, GPU-compositing, encoding, output, project, account, plugin, and diagnostics services. A Qt 6 Widgets interface sends commands to the core and never owns capture or network timing. Windows, Linux, and macOS functionality enters through platform adapters for capture, audio, permissions, and hardware encoders.

**Tech Stack:** C++20, CMake, Qt 6 Widgets without Qt WebEngine, GoogleTest, FFmpeg libraries for container/protocol support where licensing permits, native Windows Graphics Capture/WASAPI/Media Foundation APIs, Linux PipeWire/portal/V4L2/VA-API APIs, macOS ScreenCaptureKit/Core Audio/AVFoundation/VideoToolbox APIs, and CTest.

**Spec:** `docs/architecture/silly-rabbit-studio-spec.md`

## Global Constraints

- Support Windows, Linux, and macOS; implement the Windows performance slice first, then Linux adapters, then macOS adapters.
- Use C++20 and CMake; do not embed Electron or Qt WebEngine in the studio.
- Keep the normal path GPU-first: capture texture/frame -> compositor -> preview and encoder.
- Prefer hardware encoding and share one encoded path when recording and streaming settings match.
- Target under 150 MB resident memory idle and under 400 MB resident memory in the standard 1080p60 active workload.
- Target around 0-5% average application CPU in the standard 1080p60 active workload; report actual usage for heavy or software-encoded workloads.
- Keep queues bounded and keep authentication, uploads, cloud sync, and provider requests outside capture and encoding timing.
- Use the private `.rabbitstudio` project package; do not implement OBS scene or plugin compatibility.
- Never store provider passwords or raw provider tokens in project files or ordinary logs.
- Do not expose a provider as a released connector until authorization, stream start, stop, reconnect, revocation, and failure tests pass.
- Do not claim a platform is active solely because its domain responds; use the audited registry and recheck before connector release.
- Every task ends with a focused test command and a commit once the repository has been initialized.

## Repository and file map

The new repository is organized by responsibility:

```text
CMakeLists.txt                         top-level build
CMakePresets.json                      Windows/Linux/macOS presets
vcpkg.json                             pinned native development dependencies
cmake/RabbitWarnings.cmake             compiler warnings and sanitizer flags
apps/studio/main.cpp                   native application entry point
src/core/include/rabbitstudio/core/    IDs, results, clocks, lifecycle
src/core/src/                           core implementations
src/runtime/include/rabbitstudio/      queues, frame pools, scheduler
src/runtime/src/
src/capture/include/rabbitstudio/      capture contracts and synthetic source
src/capture/src/
src/capture/windows/                   Windows capture adapters
src/capture/linux/                     Linux capture adapters
src/capture/macos/                     macOS capture adapters
src/graphics/include/rabbitstudio/    GPU device and compositor contracts
src/graphics/src/
src/audio/include/rabbitstudio/        audio contracts and graph
src/audio/src/
src/output/include/rabbitstudio/       encoders, muxers, outputs, replay
src/output/src/
src/project/include/rabbitstudio/      project schema and storage
src/project/src/
src/platforms/include/rabbitstudio/    provider registry and account contracts
src/platforms/src/
resources/providers.json                audited platform metadata
src/auth/include/rabbitstudio/         OAuth, vault, and account contracts
src/auth/src/
src/plugins/include/rabbitstudio/      plugin ABI and capability model
src/plugins/src/
src/ui/include/rabbitstudio/           Qt UI contracts
src/ui/src/
tests/                                  focused GoogleTest suites
benchmarks/                             repeatable resource and pipeline tests
docs/performance/                      benchmark method and release results
docs/security/                          token and plugin security decisions
```

## Task 1: Repository foundation and portable core types

**Files:**
- Create: `CMakeLists.txt`
- Create: `CMakePresets.json`
- Create: `vcpkg.json`
- Create: `cmake/RabbitWarnings.cmake`
- Create: `src/core/include/rabbitstudio/core/error.hpp`
- Create: `src/core/include/rabbitstudio/core/result.hpp`
- Create: `src/core/include/rabbitstudio/core/ids.hpp`
- Create: `src/core/src/ids.cpp`
- Create: `apps/studio/main.cpp`
- Create: `tests/core/result_test.cpp`
- Create: `tests/core/ids_test.cpp`

**Interfaces:**
- Produces `rabbitstudio::Error`, `rabbitstudio::Result<T>`, `rabbitstudio::SourceId`, `rabbitstudio::SceneId`, `rabbitstudio::ProfileId`, and `rabbitstudio::OutputId`.
- `Result<T>` exposes `bool has_value() const`, `const T& value() const`, and `const Error& error() const`.
- `Result<void>` exposes the same `has_value()` and `error()` methods.

- [ ] **Step 1: Initialize the repository and add the failing core tests.**

```cpp
TEST(ResultTest, ErrorIsRetained) {
    Result<int> result = Error{ErrorCode::InvalidArgument, "bad value"};
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::InvalidArgument);
    EXPECT_EQ(result.error().message, "bad value");
}

TEST(IdsTest, GeneratedIdsAreNonZeroAndDistinct) {
    const auto first = SourceId::generate();
    const auto second = SourceId::generate();
    EXPECT_NE(first, SourceId{});
    EXPECT_NE(first, second);
}
```

- [ ] **Step 2: Run the focused tests and verify they fail because the core types do not exist.**

Run: `cmake --preset windows-debug && cmake --build --preset windows-debug --target rabbitstudio_core_tests`

Expected: configuration or compilation failure naming the missing `Error`, `Result`, or ID types.

- [ ] **Step 3: Implement the minimal portable types and build entry point.**

```cpp
enum class ErrorCode { InvalidArgument, NotFound, PermissionDenied, Unsupported, Io, Internal };

struct Error {
    ErrorCode code;
    std::string message;
};

template <typename T>
class Result {
public:
    Result(T value);
    Result(Error error);
    bool has_value() const noexcept;
    const T& value() const;
    const Error& error() const;
private:
    std::variant<T, Error> storage_;
};
```

Configure C++20, warnings, Qt Widgets, GoogleTest, CTest, and the `rabbitstudio_core_tests` target. `main.cpp` must construct a `QApplication`, create one empty `QMainWindow`, and exit cleanly.

- [ ] **Step 4: Run the focused tests and the empty-window smoke test.**

Run: `ctest --preset windows-debug -R "ResultTest|IdsTest" --output-on-failure`

Expected: all core tests pass. Run `build/windows-debug/apps/rabbitstudio.exe --headless --quit-after-ms 100` and expect exit code 0.

- [ ] **Step 5: Commit the foundation.**

```text
git add CMakeLists.txt CMakePresets.json vcpkg.json cmake src apps tests
git commit -m "build: establish Rabbit Studio core"
```

## Task 2: Resource monitor and benchmark harness

**Files:**
- Create: `src/diagnostics/include/rabbitstudio/diagnostics/resource_monitor.hpp`
- Create: `src/diagnostics/src/resource_monitor.cpp`
- Create: `src/diagnostics/include/rabbitstudio/diagnostics/benchmark.hpp`
- Create: `src/diagnostics/src/benchmark.cpp`
- Create: `tests/diagnostics/resource_monitor_test.cpp`
- Create: `tests/diagnostics/benchmark_test.cpp`
- Create: `benchmarks/pipeline_benchmark.cpp`
- Create: `docs/performance/reference-matrix.md`

**Interfaces:**
- `ResourceSnapshot ResourceMonitor::sample() const` returns resident bytes, app CPU percentage, GPU milliseconds, queue depth, dropped frames, encoder latency, and timestamp.
- `BenchmarkReport BenchmarkRunner::run(const BenchmarkScenario&, std::chrono::seconds)` returns mean/p95 CPU, peak/mean resident bytes, dropped frames, and pass/fail per budget.

- [ ] **Step 1: Write tests for stable samples and deterministic budget evaluation.**

```cpp
TEST(BenchmarkTest, StandardScenarioPassesWhenValuesMeetBudget) {
    BenchmarkReport report = evaluate_budget(
        ResourceSnapshot{250_MiB, 3.2, 2.0, 0, 0, 4.0},
        BenchmarkScenario::standard_1080p60());
    EXPECT_TRUE(report.memory_pass);
    EXPECT_TRUE(report.cpu_pass);
}
```

- [ ] **Step 2: Run diagnostics tests and confirm failure before implementation.**

Run: `ctest --test-dir build/windows-debug -R "ResourceMonitor|Benchmark" --output-on-failure`

Expected: failure because `ResourceMonitor` and `BenchmarkRunner` are not implemented.

- [ ] **Step 3: Implement platform-neutral accounting and platform samplers.**

Use monotonic time, process CPU time, resident-set queries, fixed-size sample storage, and no heap allocation from the capture callback. Store the standard scenario as 1920x1080, 60 FPS, one synthetic game/desktop source, one synthetic webcam, one synthetic microphone, preview enabled, and hardware-encoder mode.

- [ ] **Step 4: Run tests and the synthetic benchmark.**

Run: `ctest --test-dir build/windows-debug -R "ResourceMonitor|Benchmark" --output-on-failure` and `build/windows-debug/benchmarks/rabbitstudio_pipeline_benchmark --scenario standard-1080p60 --seconds 60 --json build/benchmark-standard.json`.

Expected: tests pass and the benchmark emits machine details, workload details, all measured values, and explicit pass/fail fields.

- [ ] **Step 5: Commit the measurement layer.**

```text
git add src/diagnostics tests/diagnostics benchmarks docs/performance/reference-matrix.md
git commit -m "feat: add resource measurement and budget checks"
```

## Task 3: Project schema, migration, and atomic storage

**Files:**
- Create: `src/project/include/rabbitstudio/project/model.hpp`
- Create: `src/project/include/rabbitstudio/project/project_store.hpp`
- Create: `src/project/src/project_store.cpp`
- Create: `src/project/src/schema_migrations.cpp`
- Create: `tests/project/model_test.cpp`
- Create: `tests/project/project_store_test.cpp`
- Create: `tests/project/migration_test.cpp`
- Create: `docs/architecture/rabbitstudio-project-format.md`

**Interfaces:**
- `Result<Project> ProjectStore::load(const std::filesystem::path&)`.
- `Result<void> ProjectStore::save_atomic(const std::filesystem::path&, const Project&)`.
- `Result<Project> ProjectStore::migrate(Project, uint32_t target_schema)`.
- `Project` contains `std::vector<Scene> scenes`, `std::vector<Profile> profiles`, `std::vector<HotkeyBinding> hotkeys`, and `uint32_t schema_version`.

- [ ] **Step 1: Write failing tests for the `.rabbitstudio` package, unknown-field preservation, and backup creation.**

```cpp
TEST(ProjectStoreTest, SaveThenLoadPreservesSceneAndSourceIds) {
    Project input = fixture_project_with_one_scene();
    ASSERT_TRUE(ProjectStore{}.save_atomic(path, input).has_value());
    auto loaded = ProjectStore{}.load(path);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded.value().scenes.front().id, input.scenes.front().id);
}

TEST(ProjectStoreTest, InvalidReplacementKeepsPreviousValidPackage) {
    ASSERT_TRUE(ProjectStore{}.save_atomic(path, fixture_project_with_one_scene()).has_value());
    write_invalid_manifest(path);
    EXPECT_TRUE(std::filesystem::exists(path / "backups"));
}
```

- [ ] **Step 2: Run project tests and verify the missing implementation failure.**

Run: `ctest --test-dir build/windows-debug -R "ProjectStore|Migration|ProjectModel" --output-on-failure`

Expected: failure because the model and store do not exist.

- [ ] **Step 3: Implement schema version 1 and atomic package writes.**

Create `manifest.json`, `scenes.json`, `profiles/`, `hotkeys.json`, `providers.json`, `assets/`, and `backups/`. Validate required IDs, reject duplicate IDs, preserve unknown JSON fields, write to a temporary sibling directory, validate the complete temporary package, move the prior package into `backups/`, and atomically promote the new package.

- [ ] **Step 4: Run project, migration, and corruption-recovery tests.**

Run: `ctest --test-dir build/windows-debug -R "ProjectStore|Migration|ProjectModel" --output-on-failure`

Expected: all tests pass, including loading a version-0 fixture and migrating it to version 1.

- [ ] **Step 5: Commit the project contract.**

```text
git add src/project tests/project docs/architecture/rabbitstudio-project-format.md
git commit -m "feat: add Rabbit Studio project format"
```

## Task 4: Bounded runtime, frame pools, and source lifecycle

**Files:**
- Create: `src/runtime/include/rabbitstudio/runtime/bounded_queue.hpp`
- Create: `src/runtime/include/rabbitstudio/runtime/frame_pool.hpp`
- Create: `src/runtime/include/rabbitstudio/runtime/source_scheduler.hpp`
- Create: `src/runtime/src/source_scheduler.cpp`
- Create: `tests/runtime/bounded_queue_test.cpp`
- Create: `tests/runtime/frame_pool_test.cpp`
- Create: `tests/runtime/source_scheduler_test.cpp`

**Interfaces:**
- `template<class T> class BoundedQueue` exposes `try_push(T)`, `try_pop(T&)`, `size()`, and `capacity()`.
- `FramePool::acquire()` returns `FrameLease`; a lease returns its slot on destruction.
- `SourceScheduler::activate(SceneId)` starts only sources referenced by the active scene; `deactivate(SceneId)` stops sources no longer referenced.

- [ ] **Step 1: Write failing tests for capacity, old-preview-frame dropping, lease reuse, and scene activation.**

```cpp
TEST(BoundedQueueTest, PushNeverExceedsCapacity) {
    BoundedQueue<int> queue(2);
    EXPECT_TRUE(queue.try_push(1));
    EXPECT_TRUE(queue.try_push(2));
    EXPECT_FALSE(queue.try_push(3));
    EXPECT_EQ(queue.size(), 2u);
}
```

- [ ] **Step 2: Run runtime tests and verify failure before implementation.**

Run: `ctest --test-dir build/windows-debug -R "BoundedQueue|FramePool|SourceScheduler" --output-on-failure`

Expected: failure because the bounded runtime types do not exist.

- [ ] **Step 3: Implement fixed-capacity storage and source lifecycle transitions.**

Use preallocated slots, explicit ownership, a single producer/consumer path for each real-time queue, and a state machine with `Stopped`, `Starting`, `Running`, `Degraded`, and `Stopping`. Preview queues may discard the oldest frame; encoded packet queues must report backpressure.

- [ ] **Step 4: Run tests with thread sanitizer where supported.**

Run: `ctest --test-dir build/windows-debug -R "BoundedQueue|FramePool|SourceScheduler" --output-on-failure`; on Linux run `cmake --preset linux-tsan && cmake --build --preset linux-tsan && ctest --test-dir build/linux-tsan -R "BoundedQueue|FramePool|SourceScheduler" --output-on-failure`.

Expected: all tests pass with no data race report.

- [ ] **Step 5: Commit the bounded runtime.**

```text
git add src/runtime tests/runtime
git commit -m "feat: add bounded real-time runtime primitives"
```

## Task 5: Capture contracts and Windows source adapters

**Files:**
- Create: `src/capture/include/rabbitstudio/capture/frame.hpp`
- Create: `src/capture/include/rabbitstudio/capture/capture_source.hpp`
- Create: `src/capture/include/rabbitstudio/capture/audio_source.hpp`
- Create: `src/capture/src/synthetic_source.cpp`
- Create: `src/capture/windows/windows_graphics_capture.cpp`
- Create: `src/capture/windows/desktop_duplication_capture.cpp`
- Create: `src/capture/windows/media_foundation_camera.cpp`
- Create: `src/capture/windows/wasapi_source.cpp`
- Create: `tests/capture/synthetic_source_test.cpp`
- Create: `tests/capture/windows_adapter_contract_test.cpp`

**Interfaces:**
- `ICaptureSource::start(const CaptureConfig&)`, `stop()`, `status()`, and `FrameLease acquire_frame()`.
- `IAudioSource::start(const AudioConfig&)`, `stop()`, and `AudioBlock acquire_block()`.
- `enum class SourceStatusKind { Stopped, Starting, Running, Degraded, Stopping, PermissionRequired, DeviceUnavailable, DriverUnsupported, FrameStalled }` and `struct SourceStatus { SourceStatusKind kind; std::string message; }`.
- `SyntheticVideoSource` and `SyntheticAudioSource` are deterministic test providers.

- [ ] **Step 1: Write failing contract tests for start/stop/status and timestamp monotonicity.**

```cpp
TEST(SyntheticSourceTest, FramesHaveMonotonicTimestamps) {
    SyntheticVideoSource source;
    ASSERT_TRUE(source.start(CaptureConfig::test_1080p60()).has_value());
    const auto first = source.acquire_frame();
    const auto second = source.acquire_frame();
    EXPECT_LT(first.timestamp_ns(), second.timestamp_ns());
}
```

- [ ] **Step 2: Run capture tests and confirm missing-provider failure.**

Run: `ctest --test-dir build/windows-debug -R "SyntheticSource|AdapterContract" --output-on-failure`

Expected: failure because capture contracts and providers do not exist.

- [ ] **Step 3: Implement synthetic providers and Windows adapters.**

Use Windows Graphics Capture as the primary desktop/window path, Desktop Duplication as fallback, Media Foundation for cameras, and WASAPI for microphone and loopback system audio. Every permission, device, driver, timeout, and frame-stall failure becomes a structured `SourceStatus` rather than a process failure.

- [ ] **Step 4: Run synthetic tests and Windows adapter smoke tests.**

Run: `ctest --test-dir build/windows-debug -R "SyntheticSource|AdapterContract" --output-on-failure`; on a Windows machine with capture permissions run `build/windows-debug/tests/rabbitstudio_capture_device_smoke --display --camera --microphone --system-audio`.

Expected: synthetic tests pass; the device smoke prints a status for each requested device and returns nonzero only for an unavailable device with a human-readable reason.

- [ ] **Step 5: Commit capture contracts and Windows providers.**

```text
git add src/capture tests/capture
git commit -m "feat: add capture contracts and Windows providers"
```

## Task 6: GPU compositor and preview

**Files:**
- Create: `src/graphics/include/rabbitstudio/graphics/gpu_device.hpp`
- Create: `src/graphics/include/rabbitstudio/graphics/compositor.hpp`
- Create: `src/graphics/src/compositor.cpp`
- Create: `src/graphics/src/mock_gpu_device.cpp`
- Create: `tests/graphics/compositor_test.cpp`
- Create: `tests/graphics/preview_scheduler_test.cpp`

**Interfaces:**
- `IGpuDevice::create_texture(FrameDescriptor)`, `upload(FrameLease)`, `submit(CompositionGraph)`, and `readback_for_test()`.
- `GpuCompositor::compose(const Scene&, const std::vector<FrameLease>&)` returns a GPU-backed `VideoFrame`.
- `PreviewScheduler::next_deadline(ResourceSnapshot, WindowState)` controls adaptive preview refresh.

- [ ] **Step 1: Write failing compositor tests for z-order, crop, opacity, transform, and unchanged-preview throttling.**

```cpp
TEST(CompositorTest, SourcesAreCompositedInZOrder) {
    auto output = compose_with_mock_gpu(fixture_scene_with_red_then_blue_source());
    EXPECT_EQ(output.pixel_at(0, 0), Color::blue);
}
```

- [ ] **Step 2: Run graphics tests and verify they fail before implementation.**

Run: `ctest --test-dir build/windows-debug -R "Compositor|PreviewScheduler" --output-on-failure`

Expected: failure because the compositor and preview scheduler do not exist.

- [ ] **Step 3: Implement the GPU composition graph and adaptive preview schedule.**

Implement textures, source transforms, crop rectangles, opacity, visibility, z-order, alpha blending, color-space metadata, and transitions. Keep test readback behind the mock device; the production path must not read the composed frame back to CPU memory.

- [ ] **Step 4: Run graphics tests and the synthetic GPU pipeline.**

Run: `ctest --test-dir build/windows-debug -R "Compositor|PreviewScheduler" --output-on-failure` and `build/windows-debug/benchmarks/rabbitstudio_pipeline_benchmark --scenario standard-1080p60 --seconds 60`.

Expected: graphics tests pass; the benchmark reports GPU composition time separately from application CPU time.

- [ ] **Step 5: Commit the compositor.**

```text
git add src/graphics tests/graphics benchmarks
git commit -m "feat: add GPU compositor and adaptive preview"
```

## Task 7: Audio graph and Windows audio integration

**Files:**
- Create: `src/audio/include/rabbitstudio/audio/audio_graph.hpp`
- Create: `src/audio/include/rabbitstudio/audio/audio_block.hpp`
- Create: `src/audio/src/audio_graph.cpp`
- Create: `src/audio/windows/wasapi_audio_graph.cpp`
- Create: `tests/audio/audio_graph_test.cpp`
- Create: `tests/audio/audio_timing_test.cpp`

**Interfaces:**
- `AudioGraph::add_source(AudioSourceId, AudioConfig)`.
- `AudioGraph::set_gain(AudioSourceId, float)`, `set_mute(AudioSourceId, bool)`, and `set_sync_offset(AudioSourceId, std::chrono::milliseconds)`.
- `AudioGraph::render_block(AudioTimestamp, AudioBlock&)` writes fixed-size samples to a preallocated block.

- [ ] **Step 1: Write failing tests for mixing, mute, gain, sync offset, clipping, and fixed block allocation.**

```cpp
TEST(AudioGraphTest, MutedSourceDoesNotReachMasterBus) {
    AudioGraph graph = fixture_graph_with_constant_sources();
    graph.set_mute(AudioSourceId{2}, true);
    AudioBlock output = graph.render_test_block();
    EXPECT_EQ(output.rms(), graph.expected_unmuted_rms());
}
```

- [ ] **Step 2: Run audio tests and confirm failure before implementation.**

Run: `ctest --test-dir build/windows-debug -R "AudioGraph|AudioTiming" --output-on-failure`

Expected: failure because the audio graph does not exist.

- [ ] **Step 3: Implement fixed-size audio processing and WASAPI sources.**

Use a master clock, one microphone bus, one system-audio bus, per-source gain/mute/monitoring, meters, sync offsets, and bounded resampling. The callback must not allocate, perform file I/O, call the network, or block on a mutex.

- [ ] **Step 4: Run audio tests and the Windows device smoke.**

Run: `ctest --test-dir build/windows-debug -R "AudioGraph|AudioTiming" --output-on-failure`; on Windows run `build/windows-debug/tests/rabbitstudio_audio_device_smoke --microphone --system-audio`.

Expected: tests pass and the smoke reports active sample rate, channel count, permission state, and underrun count.

- [ ] **Step 5: Commit audio.**

```text
git add src/audio tests/audio
git commit -m "feat: add clocked audio graph and Windows audio"
```

## Task 8: Encoding, recording, streaming packets, and replay buffer

**Files:**
- Create: `src/output/include/rabbitstudio/output/encoder.hpp`
- Create: `src/output/include/rabbitstudio/output/muxer.hpp`
- Create: `src/output/include/rabbitstudio/output/output_target.hpp`
- Create: `src/output/include/rabbitstudio/output/replay_buffer.hpp`
- Create: `src/output/src/output_engine.cpp`
- Create: `src/output/src/mkv_muxer.cpp`
- Create: `src/output/src/rtmp_output.cpp`
- Create: `src/output/src/replay_buffer.cpp`
- Create: `src/output/windows/media_foundation_encoder.cpp`
- Create: `tests/output/encoder_test.cpp`
- Create: `tests/output/recording_test.cpp`
- Create: `tests/output/replay_buffer_test.cpp`

**Interfaces:**
- `IEncoderBackend::enumerate()`, `open(const EncoderConfig&)`, `encode(const VideoFrame&)`, `flush(PacketSink&)`, and `close()`.
- `IOutputTarget::open(const OutputConfig&)`, `push(const EncodedPacket&)`, and `finish()`.
- `OutputEngine::start_recording(const EncoderConfig&)`, `start_stream(const EncoderConfig&)`, `stop_recording()`, `stop_stream()`, and `encoder_instance_count()`.
- `OutputCoordinator::start_all(std::vector<OutputConfig>)` and `stop_all()` coordinate multiple `IOutputTarget` instances.
- `ReplayBuffer::push(EncodedPacket)` and `Result<RecordingPath> save_last(std::chrono::seconds)`.

- [ ] **Step 1: Write failing tests for encoder selection, shared encoded packets, MKV close, interrupted recovery, RTMP reconnect state, and bounded replay storage.**

```cpp
TEST(OutputEngineTest, MatchingRecordAndStreamSettingsShareEncoder) {
    OutputEngine engine;
    engine.start_recording(fixture_h264_config());
    engine.start_stream(fixture_h264_config());
    EXPECT_EQ(engine.encoder_instance_count(), 1u);
}
```

- [ ] **Step 2: Run output tests and verify missing-output failure.**

Run: `ctest --test-dir build/windows-debug -R "Encoder|Recording|ReplayBuffer" --output-on-failure`

Expected: failure because output contracts and implementations do not exist.

- [ ] **Step 3: Implement hardware encoder selection, MKV recording, RTMP output, and replay.**

Use Media Foundation hardware encoders on Windows when available, a software encoder only when explicitly selected or when no hardware backend is usable, bounded packet queues, a reconnect state machine with exponential backoff capped at 30 seconds, and a rolling replay buffer with a user-configured duration and byte ceiling. Remux MKV to MP4 only after the recording is closed cleanly.

- [ ] **Step 4: Run output tests and a local synthetic recording.**

Run: `ctest --test-dir build/windows-debug -R "Encoder|Recording|ReplayBuffer" --output-on-failure` and `build/windows-debug/tests/rabbitstudio_recording_smoke --seconds 30 --output build/test-recording.mkv`.

Expected: tests pass, the MKV has decodable video/audio, the clean close produces a valid MP4 remux, and the interrupted fixture remains recoverable.

- [ ] **Step 5: Commit the output engine.**

```text
git add src/output tests/output
git commit -m "feat: add recording streaming packets and replay buffer"
```

## Task 9: Native studio UI and Windows vertical slice

**Files:**
- Create: `src/ui/include/rabbitstudio/ui/studio_window.hpp`
- Create: `src/ui/include/rabbitstudio/ui/studio_controller.hpp`
- Create: `src/ui/src/studio_window.cpp`
- Create: `src/ui/src/studio_controller.cpp`
- Create: `src/ui/src/scene_panel.cpp`
- Create: `src/ui/src/source_panel.cpp`
- Create: `src/ui/src/preview_widget.cpp`
- Create: `src/ui/src/audio_mixer_panel.cpp`
- Create: `src/ui/src/status_strip.cpp`
- Create: `tests/ui/studio_controller_test.cpp`
- Create: `tests/ui/project_ui_smoke.cpp`

**Interfaces:**
- `StudioController::new_project()`, `open_project(path)`, `save_project()`, `activate_scene(SceneId)`, `start_recording()`, `stop_recording()`, `start_stream(OutputId)`, and `stop_stream(OutputId)`.
- `enum class RecordingState { Stopped, Starting, Running, Stopping, Failed }` is exposed by `StudioController::recording_state()`.
- `StudioWindow` consumes `StudioController` signals and never calls capture, encoding, or network APIs directly.

- [ ] **Step 1: Write failing controller tests for scene activation, save/load, output state, and source errors.**

```cpp
TEST(StudioControllerTest, StartingRecordingChangesOutputState) {
    StudioController controller(fixture_runtime());
    ASSERT_TRUE(controller.start_recording().has_value());
    EXPECT_EQ(controller.recording_state(), RecordingState::Running);
}
```

- [ ] **Step 2: Run UI tests and verify failure before implementation.**

Run: `ctest --test-dir build/windows-debug -R "StudioController|ProjectUi" --output-on-failure`

Expected: failure because the controller and panels do not exist.

- [ ] **Step 3: Implement the compact native UI.**

Create the five main areas from the spec: scenes, GPU preview, sources, audio mixer, and output/status strip. Refresh meters and performance labels on a timer outside audio callbacks. Add a low-resource mode that throttles preview and diagnostics while leaving project state unchanged.

- [ ] **Step 4: Run the controller tests and complete the Windows vertical slice.**

Run: `ctest --test-dir build/windows-debug -R "StudioController|ProjectUi" --output-on-failure`; then run `build/windows-debug/apps/rabbitstudio.exe --project build/vertical-slice.rabbitstudio` and test display capture, camera, microphone, system audio, preview, local recording, save/load, and clean shutdown.

Expected: the vertical slice records a playable file, restores the scene after restart, and displays source and resource errors in the UI.

- [ ] **Step 5: Commit the Windows vertical slice.**

```text
git add src/ui tests/ui apps
git commit -m "feat: deliver Windows studio vertical slice"
```

## Task 10: Provider registry, secure accounts, OAuth, uploads, and multi-output

**Files:**
- Create: `resources/providers.json`
- Create: `src/platforms/include/rabbitstudio/platforms/provider.hpp`
- Create: `src/platforms/include/rabbitstudio/platforms/provider_registry.hpp`
- Create: `src/platforms/src/provider_registry.cpp`
- Create: `src/auth/include/rabbitstudio/auth/account_vault.hpp`
- Create: `src/auth/include/rabbitstudio/auth/oauth_flow.hpp`
- Create: `src/auth/src/account_vault.cpp`
- Create: `src/auth/src/oauth_flow.cpp`
- Create: `src/output/src/upload_worker.cpp`
- Create: `tests/platforms/provider_registry_test.cpp`
- Create: `tests/auth/account_vault_test.cpp`
- Create: `tests/auth/oauth_flow_test.cpp`
- Create: `tests/output/upload_worker_test.cpp`
- Create: `docs/security/account-token-storage.md`

**Interfaces:**
- `ProviderRegistry::find(std::string_view id) -> Result<ProviderDescriptor>`.
- `AccountVault::store(AccountId, SecureToken)`, `load(AccountId)`, `remove(AccountId)`, and `list_accounts()`.
- `OAuthFlow::authorize(const ProviderDescriptor&, BrowserLauncher&, LoopbackServer&)`.
- `UploadWorker::enqueue(UploadJob)` and `UploadWorker::status(UploadJobId)`.
- `using AccountId = std::string; using ProviderId = std::string; using UploadJobId = uint64_t; struct SecureToken { std::vector<std::byte> bytes; }; struct BrowserLauncher { Result<void> open(std::string_view url); }; struct LoopbackServer { Result<std::string> wait_for_redirect(std::chrono::seconds timeout); };`.
- `struct UploadJob { UploadJobId id; ProviderId provider; std::filesystem::path media_path; std::string title; };`.

- [ ] **Step 1: Write failing tests for active/retired/sunset registry status, token redaction, OAuth state validation, upload cancellation, and shared multi-output packets.**

```cpp
TEST(ProviderRegistryTest, RetiredDliveAndTrovoAreNotConnectorCandidates) {
    auto dlive = ProviderRegistry::load_test_registry().find("dlive");
    auto trovo = ProviderRegistry::load_test_registry().find("trovo");
    EXPECT_FALSE(dlive.has_value());
    EXPECT_FALSE(trovo.has_value());
}
```

- [ ] **Step 2: Run account and provider tests and verify missing-service failure.**

Run: `ctest --test-dir build/windows-debug -R "ProviderRegistry|AccountVault|OAuthFlow|UploadWorker" --output-on-failure`

Expected: failure because the registry, vault, OAuth flow, and worker do not exist.

- [ ] **Step 3: Add the audited registry and secure authentication flow.**

Populate `resources/providers.json` with the current candidate list from the product specification, `verified_on` set to `2026-08-30`, canonical URLs, capabilities, OAuth/device-flow/stream-key modes, and sunset or removed states. Use Windows Credential Manager/DPAPI on Windows, Keychain on macOS, and Secret Service/KWallet integration on Linux. Launch OAuth in the system browser with state and PKCE validation; never embed a browser or store provider passwords.

- [ ] **Step 4: Implement mock-provider streaming, upload workers, and multi-output coordination.**

Keep provider HTTP work in worker threads/processes. Use a mock OAuth server and mock streaming endpoint in tests. Share encoded packets when `EncoderConfig` values match; allocate a second encoder only when settings differ and the resource monitor reports capacity.

- [ ] **Step 5: Run the tests and a provider mock smoke.**

Run: `ctest --test-dir build/windows-debug -R "ProviderRegistry|AccountVault|OAuthFlow|UploadWorker" --output-on-failure` and `build/windows-debug/tests/rabbitstudio_provider_smoke --mock-oauth --mock-stream --mock-upload`.

Expected: tests pass, tokens never appear in captured logs, cancellation finishes within 2 seconds, and two matching outputs use one encoder.

- [ ] **Step 6: Commit accounts and provider orchestration.**

```text
git add resources/providers.json src/platforms src/auth src/output tests/platforms tests/auth tests/output docs/security
git commit -m "feat: add verified providers and secure account flows"
```

## Task 11: Creator controls, filters, hotkeys, profiles, replay, and diagnostics UI

**Files:**
- Create: `src/core/include/rabbitstudio/core/hotkeys.hpp`
- Create: `src/core/src/hotkeys.cpp`
- Create: `src/graphics/include/rabbitstudio/graphics/filter.hpp`
- Create: `src/graphics/src/filter_chain.cpp`
- Create: `src/ui/src/profile_panel.cpp`
- Create: `src/ui/src/hotkey_panel.cpp`
- Create: `src/ui/src/diagnostics_panel.cpp`
- Create: `tests/core/hotkeys_test.cpp`
- Create: `tests/graphics/filter_chain_test.cpp`
- Create: `tests/ui/profile_panel_test.cpp`

**Interfaces:**
- `HotkeyManager::bind(Hotkey, CommandId)`, `unbind(Hotkey)`, and `dispatch(KeyEvent)`.
- `FilterChain::append(FilterDescriptor)`, `remove(FilterId)`, and `process(GpuTexture)`.
- `ProfileManager::save(Profile)`, `activate(ProfileId)`, and `active()`.

- [ ] **Step 1: Write failing tests for hotkey conflicts, profile switching, filter ordering, and diagnostics redaction.**

```cpp
TEST(HotkeysTest, ConflictingBindingsAreRejected) {
    HotkeyManager manager;
    ASSERT_TRUE(manager.bind(Hotkey{"Ctrl+Shift+R"}, CommandId::StartRecording).has_value());
    EXPECT_FALSE(manager.bind(Hotkey{"Ctrl+Shift+R"}, CommandId::StartStreaming).has_value());
}
```

- [ ] **Step 2: Run focused tests and verify missing feature failure.**

Run: `ctest --test-dir build/windows-debug -R "Hotkeys|FilterChain|ProfilePanel" --output-on-failure`

Expected: failure because the creator-control interfaces do not exist.

- [ ] **Step 3: Implement controls with explicit resource costs.**

Add scene transitions, crop/scale/color filters, per-source mute and gain, profiles, hotkeys, replay save, dropped-frame indicators, encoder state, queue depth, CPU, RAM, and GPU metrics. Mark CPU-heavy filters in their descriptors and show their cost before enabling them.

- [ ] **Step 4: Run tests and perform the creator workflow smoke.**

Run: `ctest --test-dir build/windows-debug -R "Hotkeys|FilterChain|ProfilePanel" --output-on-failure`; then execute a 10-minute scenario that switches scenes, changes profiles, starts/stops recording, saves replay, and confirms diagnostics remain responsive.

Expected: all tests pass, no hotkey can trigger two conflicting commands, and profile changes do not rewrite provider tokens.

- [ ] **Step 5: Commit creator controls.**

```text
git add src/core src/graphics src/ui tests/core tests/graphics tests/ui
git commit -m "feat: add creator controls and diagnostics"
```

## Task 12: Linux adapters and packaging

**Files:**
- Create: `src/capture/linux/pipewire_portal_capture.cpp`
- Create: `src/capture/linux/x11_capture.cpp`
- Create: `src/capture/linux/pipewire_audio.cpp`
- Create: `src/capture/linux/v4l2_camera.cpp`
- Create: `src/output/linux/vaapi_encoder.cpp`
- Create: `packaging/linux/rabbitstudio.desktop`
- Create: `packaging/linux/rabbitstudio.appdata.xml`
- Create: `tests/capture/linux_adapter_contract_test.cpp`
- Create: `tests/output/linux_encoder_contract_test.cpp`

**Interfaces:**
- Linux adapters implement the existing `ICaptureSource`, `IAudioSource`, and `IEncoderBackend` contracts without changing portable headers.

- [ ] **Step 1: Write Linux contract tests using fake portal, PipeWire, camera, and encoder providers.**

```cpp
TEST(LinuxAdapterContractTest, WaylandPermissionFailureIsStructured) {
    auto result = fake_wayland_capture_with_denied_portal().start(CaptureConfig::test_1080p60());
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::PermissionDenied);
}
```

- [ ] **Step 2: Run Linux tests and verify they fail before adapters exist.**

Run: `ctest --test-dir build/linux-debug -R "LinuxAdapter|LinuxEncoder" --output-on-failure`

Expected: failure because Linux provider implementations do not exist.

- [ ] **Step 3: Implement Wayland/X11 capture, PipeWire audio, V4L2 camera, and VA-API encoder paths.**

Use the PipeWire ScreenCast portal on Wayland, XComposite/XShm on X11, PipeWire for microphone/system audio, V4L2 for cameras, and VA-API for hardware encoding. Return permission and missing-device states through the same diagnostics model.

- [ ] **Step 4: Run Linux headless, device, package, and budget tests.**

Run: `cmake --preset linux-debug && cmake --build --preset linux-debug && ctest --test-dir build/linux-debug --output-on-failure`; run `build/linux-debug/apps/rabbitstudio --headless --quit-after-ms 100`; run the standard 1080p60 benchmark with both Wayland and X11 sessions where available.

Expected: headless boot and tests pass, the package installs a desktop entry, and benchmark output contains Linux-specific permissions and encoder information.

- [ ] **Step 5: Commit Linux support.**

```text
git add src/capture/linux src/output/linux packaging/linux tests/capture tests/output
git commit -m "feat: add Linux capture audio encoding and packaging"
```

## Task 13: macOS adapters and packaging

**Files:**
- Create: `src/capture/macos/screen_capture_kit.cpp`
- Create: `src/capture/macos/avfoundation_camera.cpp`
- Create: `src/capture/macos/core_audio.cpp`
- Create: `src/output/macos/videotoolbox_encoder.cpp`
- Create: `packaging/macos/Info.plist.in`
- Create: `packaging/macos/rabbitstudio.entitlements`
- Create: `tests/capture/macos_adapter_contract_test.cpp`
- Create: `tests/output/macos_encoder_contract_test.cpp`

**Interfaces:**
- macOS adapters implement the existing `ICaptureSource`, `IAudioSource`, and `IEncoderBackend` contracts without changing portable headers.

- [ ] **Step 1: Write macOS contract tests for screen, camera, microphone, system audio, and permission failures.**

```cpp
TEST(MacAdapterContractTest, MissingScreenPermissionIsRecoverable) {
    auto status = fake_screen_capture_with_denied_permission().status();
    EXPECT_EQ(status.kind, SourceStatusKind::PermissionRequired);
}
```

- [ ] **Step 2: Run macOS tests and verify they fail before adapters exist.**

Run: `ctest --test-dir build/macos-debug -R "MacAdapter|MacEncoder" --output-on-failure`

Expected: failure because the macOS adapters do not exist.

- [ ] **Step 3: Implement ScreenCaptureKit, AVFoundation/CoreMediaIO, Core Audio, and VideoToolbox paths.**

Add required usage descriptions and entitlements, launch the system permission prompts, and return actionable UI status when the user has not granted screen recording, camera, microphone, or system-audio access.

- [ ] **Step 4: Run macOS headless, device, package, and budget tests.**

Run: `cmake --preset macos-debug && cmake --build --preset macos-debug && ctest --test-dir build/macos-debug --output-on-failure`; run the standard 1080p60 benchmark using VideoToolbox.

Expected: headless boot and tests pass, the app bundle contains the required entitlements, and the benchmark records macOS permission and encoder information.

- [ ] **Step 5: Commit macOS support.**

```text
git add src/capture/macos src/output/macos packaging/macos tests/capture tests/output
git commit -m "feat: add macOS capture audio encoding and packaging"
```

## Task 14: Plugin ABI, capability permissions, and crash containment

**Files:**
- Create: `src/plugins/include/rabbitstudio/plugins/plugin_abi.h`
- Create: `src/plugins/include/rabbitstudio/plugins/plugin_manifest.hpp`
- Create: `src/plugins/src/plugin_host.cpp`
- Create: `src/plugins/src/plugin_permissions.cpp`
- Create: `tests/plugins/plugin_manifest_test.cpp`
- Create: `tests/plugins/plugin_permission_test.cpp`
- Create: `tests/plugins/plugin_crash_test.cpp`
- Create: `docs/architecture/rabbitstudio-plugin-api.md`
- Create: `docs/security/plugin-capabilities.md`

**Interfaces:**
- C ABI entry point: `RabbitPluginApi rabbit_plugin_init(uint32_t host_api_version, const RabbitHostServices* services)`.
- `PluginHost::load(path)`, `unload(PluginId)`, `disable(PluginId, DisableReason)`, and `list_loaded()`.
- Manifest declares API version, platform, capabilities, requested permissions, and resource budget.

- [ ] **Step 1: Write failing tests for manifest validation, denied capabilities, incompatible API versions, and plugin crash isolation.**

```cpp
TEST(PluginManifestTest, PluginRequestingTokensIsRejectedWithoutCapability) {
    auto result = PluginHost::validate(fixture_plugin_manifest_requesting_provider_tokens());
    EXPECT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::PermissionDenied);
}
```

- [ ] **Step 2: Run plugin tests and verify missing-host failure.**

Run: `ctest --test-dir build/windows-debug -R "PluginManifest|PluginPermission|PluginCrash" --output-on-failure`

Expected: failure because the plugin host and ABI do not exist.

- [ ] **Step 3: Implement the stable C ABI, manifest validator, capability gate, and isolated runner.**

Load only compatible manifests, expose source/filter/output registration through opaque handles, deny provider-token and file-upload capabilities by default, and run untrusted plugin code in a helper process. Disable a plugin after a crash and record a redacted diagnostic.

- [ ] **Step 4: Run plugin tests and a sample plugin smoke.**

Run: `ctest --test-dir build/windows-debug -R "PluginManifest|PluginPermission|PluginCrash" --output-on-failure` and `build/windows-debug/tests/rabbitstudio_plugin_smoke --plugin tests/plugins/sample_filter.rabbitplugin`.

Expected: valid sample plugins load, unauthorized capabilities are denied, and a crashing helper cannot terminate the studio process.

- [ ] **Step 5: Commit the plugin boundary.**

```text
git add src/plugins tests/plugins docs/architecture/rabbitstudio-plugin-api.md docs/security/plugin-capabilities.md
git commit -m "feat: add versioned sandboxed plugin API"
```

## Task 15: Release hardening, provider rechecks, packaging, and final acceptance

**Files:**
- Create: `tools/verify_provider_registry.cpp`
- Create: `tools/run_release_acceptance.cpp`
- Create: `packaging/windows/installer.wxs`
- Create: `packaging/linux/flatpak.yml`
- Create: `packaging/macos/notarize.ps1`
- Create: `docs/release/acceptance-checklist.md`
- Create: `docs/release/benchmark-results.md`
- Create: `docs/privacy/data-handling.md`
- Create: `tests/integration/full_pipeline_test.cpp`
- Create: `tests/integration/account_output_test.cpp`

**Interfaces:**
- `ProviderRegistryVerifier::verify_current(const ProviderRegistry&)` returns status changes without modifying the registry automatically.
- `ReleaseAcceptance::run(AcceptanceProfile)` returns machine-readable gate results for boot, project, capture, audio, preview, recording, streaming, upload, auth, recovery, and resource budgets.

- [ ] **Step 1: Write failing integration tests for the full local pipeline, provider mock, recovery, and resource gates.**

```cpp
TEST(FullPipelineTest, SyntheticSceneCanPreviewRecordAndReplay) {
    auto result = run_synthetic_acceptance(AcceptanceProfile::standard_1080p60());
    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result.value().preview_pass);
    EXPECT_TRUE(result.value().recording_pass);
    EXPECT_TRUE(result.value().replay_pass);
}
```

- [ ] **Step 2: Run integration tests and verify remaining-gate failures are visible.**

Run: `ctest --test-dir build/windows-debug -R "FullPipeline|AccountOutput" --output-on-failure`

Expected: any unimplemented release gate is reported by name; no test silently skips capture, recording, authentication, or resource measurement.

- [ ] **Step 3: Implement release acceptance, installer/package definitions, and manual-check documents.**

Run provider verification against the audited canonical URLs, flag redirects/closures/sunset dates for review, generate benchmark JSON and Markdown, package the native application for all three operating systems, and include uninstall, permissions, token revocation, crash recovery, and privacy checks.

- [ ] **Step 4: Run the complete acceptance suite on Windows, Linux, and macOS.**

Run: `ctest --test-dir build/windows-release --output-on-failure`; run `rabbitstudio_release_acceptance --profile standard-1080p60 --json build/release-acceptance.json`; inspect the generated benchmark and acceptance documents.

Expected: each operating system has explicit pass/fail evidence for boot, project save/load, display/window/game capture, camera, microphone, system audio, GPU preview, hardware recording, provider mock, generic RTMP, upload worker, replay, recovery, CPU, RAM, and packaging. A missing device or provider sandbox is reported as an environment limitation, not a false pass.

- [ ] **Step 5: Commit release hardening.**

```text
git add tools packaging docs/release docs/privacy tests/integration
git commit -m "release: add cross-platform acceptance and packaging"
```

## Self-review checklist

- [ ] The project format, own account, provider accounts, secure token storage, and optional cloud sync are covered by Tasks 3 and 10.
- [ ] Display, window, game, camera, microphone, and system-audio capture are covered by Tasks 5, 12, and 13.
- [ ] GPU preview, scenes, sources, transitions, filters, mixer, profiles, hotkeys, replay, recording, streaming, uploading, and multi-output are covered by Tasks 6-11.
- [ ] Windows, Linux, and macOS adapters and packaging are covered by Tasks 5, 12, 13, and 15.
- [ ] Plugin API, permission boundary, and crash isolation are covered by Task 14.
- [ ] 0-5% CPU, under 150 MB idle RAM, under 400 MB active RAM, bounded queues, shared encoding, and benchmark evidence are covered by Tasks 2, 4, 6, 8, 9, and 15.
- [ ] Current, sunset, merged, retired, and unverified platform decisions are covered by Task 10 and `resources/providers.json`.
- [ ] No task depends on OBS scene or plugin compatibility.
- [ ] No step uses a placeholder, an unbounded queue, a network call from a real-time callback, or an untested release claim.
