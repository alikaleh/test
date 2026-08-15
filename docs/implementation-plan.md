# Incremental implementation plan

## Phase 0 — contracts (current)

Deliver and review architecture, dependency rules, models, native/DSP contracts, USB boundary, state machine, schema, and test strategy. Resolve codec licensing/distribution and minimum/target Android SDK before implementation.

## Phase 1 — audio foundation

1. ✅ Create Gradle build modules and Compose shell.
2. ✅ Implement pure Kotlin state reducer and tests.
3. ✅ Build C++ core with a host-test target and JNI bootstrap bridge.
4. 🟡 Implement WAV PCM decoder first; PCM/float/extensible parsing, bounded decode pumping, SPSC ring buffering, callback rendering, native descriptor inspection, Studio float conversion, and tests are complete. Platform output remains; FLAC follows through an approved dependency.
5. 🟡 Implement Oboe output backend and capability diagnostics; the platform-neutral allocation-free render stage and underrun telemetry are complete, while the Android stream backend remains.
6. ⬜ Add basic queue/player, MediaSession service, and honest output status.
7. 🟡 Validate PCM vectors, x-runs, lifecycle, and measured latency; parser/ring/lifecycle vectors are covered, device output measurements remain.
8. ⬜ Add gapless for compatible WAV/FLAC fixtures before crossfade.

Exit: reliable offline playback and diagnostics; no direct USB/bit-perfect marketing claim.

## Phase 2 — USB feasibility and DAC support

1. Implement descriptor parser against captured binary fixtures.
2. Ship platform-routed USB detection/monitoring.
3. Prototype direct isochronous transport behind a build/runtime capability flag.
4. Validate legal/API/distribution feasibility and a physical hardware matrix.
5. Implement deterministic negotiation and explicit fallback reasons.
6. Enable `BIT_PERFECT_VERIFIED` only for paths meeting the evidence policy.

Exit: attach/detach, permission, capabilities, negotiation, and tested output paths work; unsupported devices are reported honestly.

## Phase 3 — validated DSP minimum

1. Pre-gain and smoothed 10-band PEQ.
2. Sample-peak limiter initially; use “true peak” only after validated oversampling.
3. Atomic graph configuration and lock-free parameter queue.
4. Loudness-matched A/B and serializable presets.
5. Reference signal, response, clipping, and real-time safety tests.
6. Studio UI and CPU/x-run diagnostics.

Exit: DSP is stable under normal tested load and is never labeled bit-perfect.

## Phase 4 — local library

MediaStore/SAF scanning, Room schema/migrations, albums/artists/tracks/folders/genres/favorites/recent, FTS search, playlists, draft metadata edits, artwork, and LRC. Validate revocable permissions and provider-safe writes.

## Phase 5 — hearing personalization

Safety/onboarding, adaptive per-ear relative test, calibration framework, graph, conservative compensation fitting, configurable gain cap (default maximum +12 dB), automatic headroom, and limiter. Clinical labels remain impossible without a complete calibration record.

## Phase 6 — advanced DSP

One node at a time: dynamic EQ, bass, perceptual harmonic enhancement, saturation, stereo, ReplayGain/R128. Each gets bypass, serialization, objective tests, CPU budget, and user-facing limitations.

## Phase 7 — batch export

Persistent WorkManager-backed queue where appropriate, native offline graph, cancellation/recovery, safe destination writes, WAV/FLAC then licensed MP3/optional ALAC. Never overwrite originals by default.

## Phase 8 — optional ML experiments

Only after DSP validation. Benchmark offline quantized models for memory, speed, thermal load, artifacts, and failure behavior. ML is off by default and never executes in a way that blocks the audio callback. RNNoise is restricted to validated noise-suppression scenarios.

## Cross-cutting decisions still required

- minimum/target SDK and supported ABI set
- codec libraries, licenses, patents, and distribution constraints
- direct USB transport feasibility and dependency license
- database encryption requirement/threat model
- supported calibration hardware/process
- baseline physical device/DAC test matrix
- measurable CPU, x-run, startup, scan, and battery budgets

No unresolved decision is replaced with an invented capability.
