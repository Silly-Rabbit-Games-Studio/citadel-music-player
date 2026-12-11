# Windows display recorder

The Windows build now includes a bounded primary-display capture path that feeds Windows Graphics Capture frames directly into the Media Foundation H.264 MP4 writer.

Executable:

```text
build/windows-debug-recording/Debug/rabbitstudio_record_primary_display.exe
```

Example from the repository root:

```powershell
& .\build\windows-debug-recording\Debug\rabbitstudio_record_primary_display.exe `
  --output .\build\windows-debug-recording\rabbitstudio-recording.mp4 `
  --duration-ms 5000
```

The command returns a frame count and writes a playable MP4 when the Windows capture permission and graphics device are available. `--width` and `--height` can be supplied when a different output size is needed.

Current boundaries:

- The source is the primary display; window/game selection is not wired yet.
- The recording contains video only; WASAPI audio is not connected yet.
- Rabbit Studio does not currently expose an OBS WebSocket v5 server, so the Personal AI Helper’s existing localhost OBS WebSocket bridge cannot control this executable yet.
- Live RTMP streaming, provider OAuth, and signed packaging remain separate release gates.
