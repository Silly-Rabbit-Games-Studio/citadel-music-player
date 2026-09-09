# Stilly Rabbit Studios Music Player

Stilly Rabbit Studios Music Player is a private desktop studio for capturing a screen, game, camera, microphone, and system audio; arranging scenes; recording locally; and streaming to supported services.

## Windows release

Tagged releases are built by GitHub Actions. The Windows installer is published to the GitHub release and is what the in-app updater checks for.

The application checks for updates automatically once per day by default. Users can also run `Help > Check for Updates...` or disable automatic checks from the Help menu.

## Local build

The project uses CMake, C++20, Qt 6, FFmpeg, and GoogleTest through vcpkg.

```powershell
cmake --preset windows-debug
cmake --build --preset windows-debug
ctest --preset windows-debug --output-on-failure
```

The current Windows validation target is a native Windows build. Linux and macOS packaging metadata is kept portable for later platform builds.

## Release

Create and push a version tag such as `v0.2.0`. The workflow builds the Release configuration, runs the tests, creates the NSIS installer, and attaches it to the GitHub release.
