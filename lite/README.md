# Citadel Music Player Lite

Experimental Windows edition using the installed Microsoft Edge WebView2 runtime instead of Electron. Version 1.1 adds local music, playlist selection, play, pause, next, volume, mini/restore, Boss Mode, website navigation, and all CTC service shortcuts.

Run `Citadel Music Player Lite.exe`. Keep the two Microsoft WebView2 DLLs and the `runtimes` folder beside it.

Website logins persist in `%LOCALAPPDATA%\CTCPlayer\EdgeProfile`. CTC Player never reads or stores passwords itself.

This edition gives protected services the best available embedded Windows browser environment, but Spotify, Apple Music, and TIDAL retain control over DRM playback and may still reject an embedded WebView. No protected media components are copied or bypassed.

Published by GameForge Collective Studios. See the packaged application and Microsoft WebView2 licenses.

