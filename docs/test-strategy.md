# Test and objective validation strategy

## Test pyramid

### Pure unit tests

- audio format matching and fallback reason codes
- bit-perfect truth policy (including every disqualifier)
- playback state transitions and stale-event rejection
- preset serialization/migration/validation
- audiogram adaptive protocol and calibrated/relative labeling
- smoothing, target curve, boost cap, preamp/headroom calculation
- LRC parsing, duplicate timestamps, offsets, encodings
- metadata draft conflict handling
- Room migrations and batch state recovery

### Native DSP tests

Reference inputs: zero, impulse, full-scale/low-level sine, logarithmic sweep, two-tone, white/pink noise, and pathological floating values.

| Component | Required checks |
|---|---|
| Gain/ramp | exact settled gain, monotonic click-free ramp, no denormals |
| Biquad/PEQ | frequency response vs double-precision reference, stability, parameter boundaries |
| Graph | ordering, bypass, serialization equivalence, no unexpected gain |
| Resampler | rate accuracy, passband/stopband, alias rejection, deterministic length |
| Limiter | ceiling, release behavior, inter-sample tests before any true-peak label |
| Stereo | width response, correlation guard, mono fold-down |
| Harmonics/saturation | THD spectrum, DC offset, clipping, bounded output |
| Loudness | conformance vectors for implemented EBU R128 subset |

Golden tolerances are numerical and sample-rate-specific. Updating a golden artifact requires review and an explanation, not a blanket snapshot refresh.

### Real-time safety tests

- instrument allocations and assert zero allocation after `Prepare`
- compile a test build that detects locks/I/O on callback thread
- randomized parameter events at queue capacity
- long playback soak tests with x-run/underrun counters
- CPU stress and thermal tests on low/mid/high target devices
- graph exchange and output detach under load

Target latency under suitable conditions is aspirational. Reports show buffer, DSP, platform, and hardware components separately, with unknown values labeled unknown.

### Android integration tests

- MediaSession commands, notification, lock-screen metadata
- audio focus gain/transient/loss and Direct-mode pause policy
- headset unplug and route changes
- foreground-service lifecycle under current Android restrictions
- scoped-storage grants revoked/restarted
- media scan updates/deletes and FTS search
- background playback process recreation
- USB attach, permission grant/deny, detach during prepare/playback

### USB hardware matrix

Maintain a versioned matrix by phone/tablet, Android version/build, DAC, hub/cable/power topology, UAC version, and tested formats. Test:

- descriptor parsing including malformed fixtures
- alternate-setting and clock selection
- exact and fallback negotiation
- 44.1/48 kHz family switching
- 16/24/32 container handling
- detach, suspend/resume, permission revocation
- packet underruns and recovery
- DoP/native DSD only where explicitly supported

A simulator/fake transport covers deterministic CI. Physical-device runs are required before capability release.

## Objective external validation

Use a trusted analyzer/loopback fixture where available to measure:

- actual sample rate and channel mapping
- bit transparency using known PCM vectors/checksums at the receiver
- frequency/phase response
- THD+N and harmonic spectrum
- noise floor and dynamic range
- sample and true peak behavior
- latency and channel separation

Software state alone is not proof of analog performance. UI truth evidence and external validation are separate fields.

## CI gates

1. Kotlin lint/static analysis and unit tests.
2. Native warnings-as-errors, sanitizers on host tests, and DSP numerical tests.
3. Android instrumentation smoke tests.
4. Room migration tests.
5. Reproducible release configuration and codec/license inventory.
6. No release claim for a format/backend lacking matrix evidence.

## Acceptance slices

Each feature is accepted only when its interface, minimal implementation, automated tests, behavior validation, UI integration, measured performance, and documented platform limitations are present. Phase completion does not rely on UI screenshots alone.
