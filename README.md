# Silly Rabbit Music Player

_Formerly CTC Player and Citadel Music Player. Settings and website sign-ins from Citadel Music Player builds carry over._

## Repository layout

| Folder | What it is |
| --- | --- |
| `app/` | **The combined Silly Rabbit Music Player** (C++20, Qt 6, FFmpeg): recording and streaming studio, with the music player being rebuilt inside it. Formerly Rabbit Video Studios. See `app/README.md`. |
| `full/` | Current music player release, 2.x (Electron). Retired once `app/` has the same features. |
| `lite/` | Current Lite edition, 2.x (WebView2). Retired once `app/` has the same features. |

Silly Rabbit Music Player is a downloadable music and media player from **GameForge Collective Studios**. The main edition combines a local audio/video library with secure website navigation. Silly Rabbit Music Player Lite uses Windows WebView2 for lower memory and download size.

## Features

Play, pause, previous, next/skip, ±10-second seeking, shuffle, repeat-one, repeat-all, automatic playlist advance, volume, mini mode, Boss Mode, and a Winamp-style audio-reactive spectrum. Local formats include MP3, WAV, AAC, M4A, FLAC, OGG, Opus, WebM, MP4, MOV, MKV, and AVI when the browser engine has the required codec.

Website logins remain in each edition's private browser profile. The player never reads or exports passwords. Streaming providers control subscriptions, DRM, regional access, embedding, codecs, and screen-capture protection.

## Build

- `npm test`
- `npm run build:full`
- `npm run build:lite`
- `npm run verify:release`

The Windows release contains a full installer and a Lite ZIP. A macOS build must be produced and tested on macOS.

See [LICENSE.md](LICENSE.md) and [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
