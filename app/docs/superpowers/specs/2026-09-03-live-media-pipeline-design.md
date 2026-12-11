# Rabbit Studio Live Media Pipeline

Date: 2026-09-03

## Purpose

Connect Rabbit Studio's existing capture, audio, encoder, and RTMP output boundaries so a configured stream-key destination can receive timestamped video and audio. The provider selector, retired-provider cleanup, and Medal clip workflow remain separate from this pipeline.

## Goals

- Carry timestamped H.264 video and AAC audio packets through a bounded output path.
- Prefer native hardware encoding on Windows while keeping the encoder boundary portable for Linux and macOS adapters.
- Use FFmpeg's FLV muxer for RTMP and RTMPS destinations.
- Keep stream keys in memory for the active session only; never write them to QSettings, project files, logs, or error messages.
- Surface connection, packet-write, reconnect, and shutdown failures in the existing status area.
- Preserve the existing deterministic reference encoder and fake output behavior for unit tests.

## Non-goals for this slice

- Provider OAuth, account metadata, chat, titles, thumbnails, or provider-specific APIs.
- Automatic provider server discovery.
- Medal public broadcasting. Medal continues to handle clips, imports, folders, and friend live sharing.
- Release certification. A real provider account, real capture device, real audio device, and packaged runtime are still required before the release gates can become green.

## Architecture

### Media packet contract

Keep the existing video `EncodedPacket` contract for reference recording tests and add a media-kind/timestamped packet boundary for live output. Video packets carry H.264 payloads; audio packets carry AAC payloads. Packet storage is bounded by the output queue and packets are moved into queue-owned storage before the producer buffer is reused.

The live sink accepts only packets with a supported codec, non-empty payload, monotonic timestamps, and a valid stream kind. Invalid packets fail locally without reaching FFmpeg.

### Encoders

The capture/compositor output is converted to the configured video format by a platform encoder. Windows uses the existing Media Foundation boundary for hardware-preferred H.264 and adds an AAC audio encoder boundary for WASAPI samples. Linux and macOS retain their existing adapter interfaces and can provide platform-specific implementations behind the same packet contract.

The reference encoder remains test-only and is never presented as valid live media.

### Output engine

`OutputEngine` owns the configured live target, a bounded packet queue, and the worker that drains packets into `RtmpOutput`. Starting a stream validates the endpoint and key, opens the target, then starts the worker. Stopping the stream requests the worker to drain or cancel, writes the trailer, closes the target, and clears the active key from the live configuration.

The output worker reports transport failures, applies the existing capped reconnect backoff, and stops cleanly when the user requests shutdown. It does not retry invalid configuration or malformed packets.

### RTMP/RTMPS target

`RtmpOutput` uses FFmpeg's `libavformat` FLV muxer with one H.264 video stream and one AAC audio stream. The server URL and stream key are combined only in process memory for the connection attempt. No combined URL is logged or returned in an error.

The target supports both `rtmp://` and `rtmps://`. Provider-specific presets may populate a server URL later, but the first live path accepts the server URL explicitly so it also works for custom destinations.

### UI and provider boundaries

The Stream Settings page continues to expose service, server, stream key, Show/Hide, Connect Account, and Use Stream Key controls. Use Stream Key validates and configures the active session; Start Streaming performs the network connection. The UI reports that the key is session-only.

OAuth buttons remain browser handoffs until a provider client configuration, token exchange, and native vault implementation are available. Facebook, TikTok, and other manually reviewed services remain visible but are not claimed as native connectors until their server/key or OAuth path is verified.

## Error handling

- Empty or malformed server/key: immediate validation error; no network call.
- FFmpeg context, socket, or header failure: stream remains stopped and the redacted transport error is shown.
- Invalid packet: stream fails with a packet-contract error and does not send the packet.
- Transport loss: enter reconnecting state with capped exponential delay; stop retries on user cancellation.
- Shutdown: release FFmpeg resources and clear in-memory stream credentials.

## Verification

1. Add failing unit tests for the media packet contract, audio/video stream setup, invalid packet rejection, and output-engine worker lifecycle.
2. Implement the smallest packet and sink changes until those tests pass.
3. Run the complete CTest suite on Windows Debug.
4. Run a local RTMP test server or a real provider test stream with a user-owned key, then verify that the provider receives both moving video and audio.
5. Keep `provider_auth`, `real_stream_output`, and `release_ready` false until the live provider/device/package checks succeed.

## Acceptance boundary

This design is complete when the code has a tested, bounded H.264/AAC path from native capture/audio into the FFmpeg RTMP target and the UI reports failures correctly. It is not release-ready until a real account receives a verified stream and the packaged application passes the native capture, audio, encoder, security, and packaging checks.
