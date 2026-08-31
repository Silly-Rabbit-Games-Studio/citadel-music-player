# Release acceptance checklist

The acceptance runner reports verified reference behavior separately from release blockers. A green unit-test suite
does not make this project stream or record a playable file until the native capture, audio, encoder, muxer, account,
transport, upload, and package gates pass. The current Windows display path is implemented and smoke-verified, but the
overall native-capture gate remains open until window/game fallback and the remaining device paths are verified.

Required final evidence:

- Windows Graphics Capture or equivalent game/window/display capture.
- WASAPI microphone and system-audio capture with permission and underrun reporting.
- Media Foundation or another verified hardware encoder.
- Standards-compliant playable recording and RTMP output.
- Real OAuth token exchange stored in Windows Credential Manager/DPAPI, macOS Keychain, or Linux Secret Service/KWallet.
- Provider start/stop/reconnect/revoke tests and upload cancellation tests.
- Linux and macOS builds, signed packages, and permission smoke tests.
- Resource measurements for idle and standard 1080p60 active workloads.
