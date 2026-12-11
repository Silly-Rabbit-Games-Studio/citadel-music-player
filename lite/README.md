# Citadel Music Player Lite

Windows Lite edition using the installed Microsoft Edge WebView2 runtime instead of Electron. The major 2.0 update adds local music, playlist selection, play, pause, next, volume, mini/restore, Boss Mode, website navigation, service shortcuts, and a GitHub update checker.

Run `Citadel Music Player Lite.exe`. Keep the two Microsoft WebView2 DLLs and `WebView2Loader.dll` beside it.

Website logins persist in `%LOCALAPPDATA%\SillyRabbitGamesStudio\StillyRabbitStudiosMusicPlayerLite\Profile` (folder name kept from earlier builds so sign-ins carry over). The player never reads or stores passwords itself.

This edition gives protected services the best available embedded Windows browser environment, but Spotify, Apple Music, and TIDAL retain control over DRM playback and may still reject an embedded WebView. No protected media components are copied or bypassed.

Published by GameForge Collective Studios. Use **CHECK FOR UPDATES** to see whether a newer release is published and open its download page. See the packaged application and Microsoft WebView2 licenses.

