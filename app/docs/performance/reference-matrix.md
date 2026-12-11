# Silly Rabbit Studio Performance Measurement

## Standard scenario

The standard scenario is 1920x1080 at 60 FPS with two synthetic video sources, preview enabled, and hardware-encoder mode enabled. It measures application overhead rather than the game, browser, driver, encoder hardware, or other processes.

The release budget is:

- Idle resident memory: under 150 MB.
- Standard active resident memory: under 400 MB.
- Standard active average application CPU: around 0-5%.
- Dropped frames: zero in the synthetic pipeline.

## Measurement procedure

1. Build the Debug or Release configuration with the project vcpkg toolchain.
2. Run `rabbitstudio_pipeline_benchmark --scenario standard-1080p60 --seconds 60 --json build/benchmark-standard.json`.
3. Record the operating system, CPU model, GPU model, driver, resolution, source count, preview state, encoder, and output targets.
4. Repeat the test three times after a fresh application start and retain each JSON result.
5. Report mean and p95 CPU, peak and mean resident bytes, dropped frames, encoder latency, and any unavailable hardware feature.

## Interpretation

The CPU target applies to the studio process. Software encoding, 4K output, CPU-heavy filters, additional encoders, or many active sources may exceed the target and must be reported with the workload that caused the increase.

No cross-platform performance claim is valid until the same scenario has been run on Windows, Linux, and macOS with the corresponding capture and hardware-encoder adapters.
