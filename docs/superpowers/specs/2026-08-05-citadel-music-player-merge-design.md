# Citadel Music Player Merge Design

## Product identity

The product is **Citadel Music Player**, published by **GameForge Collective Studios**. That identity appears consistently in the window title, interface, installer metadata, documentation, copyright notices, and GitHub repository.

## Repository and releases

One public GitHub repository contains the source, documentation, license notices, build instructions, issue tracker, and downloadable releases. It produces two applications:

- **Citadel Music Player**: the primary Electron edition for Windows and, when built on macOS, macOS.
- **Citadel Music Player Lite**: a lower-memory Windows edition using the installed Microsoft Edge WebView2 runtime.

The two editions share product wording and features where their browser engines permit it. They remain separate downloads because combining both browser engines into one executable would increase size and complexity without reducing memory use.

## Main-player interface

The existing pictured layout remains the primary interface: website content fills the main area and a compact control deck stays on the right. The deck includes:

- Play and pause
- Previous and next/skip
- Seek backward 10 seconds and forward 10 seconds
- Shuffle with a visible on/off state
- Repeat with off, repeat-one, and repeat-all states
- Local library and playlist
- Volume
- Mini mode
- Boss Mode
- Service selector and address field

Controls first target local media. When a website is active, the player uses supported browser media APIs and accessible site controls. A site may prevent remote control of some functions; the player reports that limitation instead of pretending the action succeeded.

## Audio-reactive visualizer

The colored display bars behave like a Winamp-style spectrum analyzer. While supported audio or video is playing, the bars respond to measured bass, midrange, and treble energy rather than following a decorative fixed animation. They settle to an idle state when playback is paused or stopped and react to the actual output level without changing the sound.

Local media uses the browser engine's Web Audio analyser. Website media uses the same analyser only where the site and browser security model permit access. Cross-origin or DRM-protected services may block direct audio sampling; for those services, the display uses a clearly identified playback-state animation and never attempts to bypass protected playback. The visualizer includes an on/off setting for accessibility and lower resource use.

## Local media

The library accepts MP3, WAV, AAC, M4A, FLAC, OGG, Opus, WebM, MP4, MOV, MKV, and AVI files. Playback depends on codecs available through the selected engine and operating system. Unsupported codecs produce a clear error.

Local playlists support automatic advance, previous/next navigation, shuffle, repeat-one, repeat-all, and manual seeking. MIDI is outside this release because it requires a separate synthesizer and soundfont licensing decision.

## Website services

Shortcuts include YouTube Music, YouTube, Spotify, Apple Music, TIDAL, SoundCloud, Bandcamp, Mixcloud, Twitch, Kick, Netflix, Disney+, Max, Hulu, Prime Video, Peacock, Paramount+, ESPN+, and Crunchyroll.

Regular login sessions persist inside each edition's browser profile. The application never reads, exports, or stores passwords itself. Each service controls authentication, subscriptions, geographic availability, embedding, codecs, DRM, and screen-capture restrictions. Protected services may require an external supported browser or installed application.

## Licensing

GameForge Collective Studios owns the new Citadel Music Player source and branding. The repository includes a source-available GameForge Collective Studios license that allows people to download and use official builds but does not transfer the studio's trademarks or ownership.

Third-party components retain their original licenses. Distribution includes:

- Electron license and Chromium notices with the full edition
- Microsoft WebView2 SDK license and notices with the Lite edition
- A consolidated `THIRD-PARTY-NOTICES.md`
- A clear services notice stating that streaming websites and their content are not owned, bundled, sublicensed, or endorsed by GameForge Collective Studios

The application includes an About/Licenses view linking to these notices. No website code, DRM component, music, artwork, or video is copied into the repository unless GameForge Collective Studios owns it or has separate permission.

## Packaging

Windows release artifacts are named:

- `Citadel-Music-Player-<version>-Windows-x64.exe`
- `Citadel-Music-Player-Lite-<version>-Windows-x64.zip`

The full installer contains required Electron and Chromium notices. The Lite ZIP contains the application, WebView2 SDK assemblies, loader, Microsoft notices, application license, third-party notices, and README.

## Error handling

Navigation failures show a recoverable message while leaving the controls usable. Unsupported media reports the filename and likely codec issue. Website playback restrictions distinguish between a navigation failure, an authentication requirement, and protected playback. Local playlist state survives an individual media failure and can continue to the next item.

## Verification

Before release:

- Validate JavaScript syntax and compile the Windows Lite edition.
- Test local MP3 and MP4 playback, pause, seeking, previous/next, shuffle, repeat-one, repeat-all, and automatic advance.
- Verify that the spectrum responds to local audio frequencies, becomes idle when paused, and can be disabled.
- Test website navigation and persistent login profiles without recording credentials.
- Test mini and Boss modes.
- Confirm installer and ZIP contents include all required licenses.
- Check the main and Lite downloads start on a clean Windows account with WebView2 installed.
- Confirm the repository contains no passwords, cookies, browser profiles, copyrighted media, or private build artifacts.

## GitHub publication

The unified repository is prepared locally first. Publication uses the user's authenticated GitHub account. The initial public release includes source, documentation, licenses, the Windows full installer, and the Windows Lite ZIP. Uploading is performed only after local verification and confirmation of the destination repository name.
