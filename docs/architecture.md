# Architecture and module dependency graph

## Runtime architecture

```mermaid
flowchart TB
  UI[Compose presentation] --> APP[Application controllers]
  APP --> DOMAIN[Domain models and policies]
  APP --> STORAGE[Room / MediaStore / SAF]
  APP --> BRIDGE[JNI command and event bridge]
  BRIDGE --> CORE[Native C++ audio core]
  CORE --> DEC[Decoder]
  CORE --> GRAPH[DSP graph]
  CORE --> OUT[Output backend]
  CORE --> DIAG[Diagnostics]
  OUT --> AA[Oboe / AAudio backend]
  OUT --> USB[USB DAC backend]
  USB --> DAC[External DAC]
```

The UI submits commands and observes immutable snapshots. It never owns buffers or calls an audio callback. The JNI bridge maps commands to bounded lock-free queues. The audio thread publishes compact telemetry to a second single-producer/single-consumer queue.

## Gradle/native modules

```mermaid
flowchart LR
  app --> feature_player
  app --> feature_studio
  app --> feature_audiogram
  app --> feature_library
  app --> feature_settings
  app --> playback_service

  feature_player --> domain
  feature_studio --> domain
  feature_audiogram --> domain
  feature_library --> domain
  playback_service --> domain

  feature_library --> data_media
  feature_audiogram --> data_db
  playback_service --> data_db
  playback_service --> native_bridge
  native_bridge --> native_core

  data_media --> data_db
  data_db --> domain
  native_bridge --> domain
```

Proposed directories:

```text
app/                         composition root and navigation
feature/player/              player UI
feature/studio/              DSP controls and A/B
feature/audiogram/           test and compensation UI
feature/library/             browse/search/edit UI
feature/settings/            diagnostics, safety, devices
playback-service/            MediaSession and foreground lifecycle
domain/                      pure Kotlin models and policies
data/database/               Room database and repositories
data/media/                  MediaStore, SAF, metadata, LRC
native/bridge/               JNI adapters only
native/core/                 C++ audio engine
native/core/include/         stable contracts
native/core/src/dsp/         DSP nodes
native/core/src/output/      Oboe and USB backends
tools/audio-validation/      offline reference-signal analysis
```

## Dependency rules

1. `domain` has no Android, Room, JNI, or UI dependency.
2. Features depend on domain use cases, not concrete repositories.
3. Native code has no dependency on Compose, services, or Kotlin object lifetimes.
4. JNI performs conversion and ownership transfer only; policy stays in domain/core.
5. Storage does not call native audio code.
6. Output backends implement one native contract and report capabilities rather than being queried through backend-specific UI code.

## Runtime threads

| Thread | Responsibilities | Forbidden |
|---|---|---|
| Audio callback | consume decoded PCM, execute active graph, write output | allocation, file/network I/O, blocking locks, heavy logs, JNI callbacks |
| Decode worker | demux/decode, fill bounded PCM ring | UI work, unbounded buffering |
| Control worker | build graph snapshots, load presets, negotiate formats | touching callback-owned mutable state |
| USB transfer worker | submit/reap transfers where backend permits | DSP/UI work |
| Database/scan workers | Room, MediaStore, metadata, indexing | audio callback access |
| Main | Compose and user interaction | decode/DSP/file operations |

Graph changes are prepared off-thread and atomically exchanged at block boundaries. Parameter-only changes use bounded lock-free events and sample/block smoothing.

## Audio paths

### Direct

`source -> decoder -> format negotiation -> output`

No DSP, gain normalization, channel mixing, or software resampling is allowed. If exact source format is unavailable, the status is not bit-perfect; policy may stop or use a user-approved fallback.

### Studio

`source -> decoder -> optional resampler -> pre-gain -> personal EQ -> PEQ -> dynamic EQ -> bass -> harmonics -> saturation -> stereo -> loudness(optional) -> true-peak limiter -> output`

The visible status is always `DSP_ACTIVE` while any content-changing node is active.

### Offline restoration/export

Uses the same deterministic DSP node implementations outside the real-time callback, followed by an encoder. Writes to a new destination by default and uses an atomic temporary-file/finalize workflow.

## Ownership and backpressure

- Decoder and output exchange fixed-capacity planar/interleaved PCM blocks through ring buffers.
- Buffer sizes and maximum channels are fixed during stream preparation.
- Queue saturation is observable and increments a diagnostic counter; it cannot cause unbounded allocation.
- End-of-track markers share the PCM timeline to support gapless playback.
- The next track is opened and primed before the current track's terminal frame.

## Security/privacy boundary

Audio and audiogram data remain local. Any future network feature must be optional, separately consented, and outside the core dependency path. USB permission is requested only for the selected attached device. Media access uses MediaStore/SAF and least privilege.
