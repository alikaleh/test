# On-Device Audiophile Studio

Android-first, offline-first music playback, DSP, hearing personalization, and USB DAC project.

Architecture contracts are complete and **Phase 1: audio foundation** is in progress. The first vertical slice now contains an Android/Compose application shell, pure Kotlin playback state machine and truth policy, a C++20 native core, JNI loading, and host-native tests. No hardware capability is considered supported until detected and validated at runtime.

## Phase 0 deliverables

1. [Architecture and module graph](docs/architecture.md)
2. [Domain and data models](docs/data-models.md)
3. [Native audio and DSP contracts](docs/audio-engine-contracts.md)
4. [USB DAC abstraction and constraints](docs/usb-dac.md)
5. [Playback state machine](docs/playback-state-machine.md)
6. [Storage schema](docs/storage-schema.md)
7. [Test and objective validation strategy](docs/test-strategy.md)
8. [Incremental implementation plan](docs/implementation-plan.md)

## Current implementation

- `:app`: Android 8+ (API 26), Jetpack Compose dark studio console and JNI bootstrap
- `:domain`: platform-independent playback models, state reducer, output truth policy, and tests
- `native/core`: C++20 engine lifecycle, truth policy, bounded WAV decode pump, SPSC PCM ring, and allocation-free callback renderer
- Native WAV support currently covers RIFF/WAVE PCM, IEEE float32, and canonical WAVE_FORMAT_EXTENSIBLE PCM while preserving source bytes for Direct mode
- Bounded decode-worker backpressure, EOS/drain signaling, callback underrun silence, and atomic render diagnostics
- Studio PCM-to-float conversion for 8/16/24/32-bit integer and float32 input, including non-finite sample sanitization
- First real-time-safe DSP primitive: a lock-free commanded, click-resistant smoothed pre-gain node
- Android Storage Access Framework file selection and background native WAV inspection through a seekable file descriptor
- `native/core/tests/run_host_tests.sh`: dependency-free host C++ tests for lifecycle, truth policy, decoding/seek, malformed input, ring/pump/render behavior, conversion, and gain smoothing

Android compilation requires JDK 17, Android SDK 35, NDK, CMake 3.22.1, and Gradle 8.9. The Gradle wrapper properties are pinned, but the wrapper JAR could not be generated in this sandbox because Java/Gradle and outbound artifact access are unavailable.

Run the currently available native validation with:

```sh
native/core/tests/run_host_tests.sh
```

## Invariants

- `BIT_PERFECT_VERIFIED` is never inferred merely from selected settings.
- Direct mode and DSP mode are separate pipelines.
- Uncalibrated hearing tests produce relative thresholds, not clinical dB HL.
- The real-time callback allocates no memory, performs no I/O, takes no blocking locks, and emits no heavy logs.
- Original media is never overwritten without explicit confirmation.
- Core playback, library, DSP, profiles, lyrics, and batch processing are local-first.

## Priority

Audio correctness > reliability > latency > battery efficiency > visual effects.
