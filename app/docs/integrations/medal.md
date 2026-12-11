# Medal integration

Rabbit Studio keeps the recording path native C++20 and treats Medal as an optional handoff rather than a second recorder.

## Sign-in

The `Sign in to Medal` button opens `https://medal.tv` in the system browser. Rabbit Studio never asks for or stores a Medal password. Medal remains responsible for its own account session.

Medal's documented developer feature is a local auto-clipping endpoint. It uses a public key and a loopback request; it is not a cloud OAuth or upload credential. Rabbit Studio builds that request through `MedalBridge` and keeps the transport injectable so provider work stays outside the capture and encoder timing path.

## Recording handoff

`MedalBridge::export_recording` copies a finalized `.mkv` or `.mp4` into a user-selected Medal external-recorder folder. It writes a `.part` file first and renames it only after the copy completes, so Medal cannot import a partial recording.

Configure the destination in Medal under `Settings > PC Storage > Other | Recording > External Recorders Import Locations`. Medal can then detect new recordings from Rabbit Studio.

## Scope

The bridge does not scrape Medal, embed the Medal application, depend on the unofficial GitHub clients, or claim a released Medal OAuth connector. The provider registry records Medal as `Unverified` until an official account API, upload API, and end-to-end revocation/recovery tests exist.
