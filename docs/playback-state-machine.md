# Playback state machine

```mermaid
stateDiagram-v2
  [*] --> Idle
  Idle --> Preparing: prepare(source, mode, output)
  Preparing --> Ready: decoder + negotiation + backend ready
  Preparing --> Error: open/permission/negotiation failure
  Ready --> Playing: play
  Ready --> Idle: release
  Playing --> Paused: pause
  Paused --> Playing: play
  Playing --> Seeking: seek
  Paused --> Seeking: seek
  Seeking --> Playing: seek complete [resume=true]
  Seeking --> Paused: seek complete [resume=false]
  Playing --> Ready: end of queue
  Playing --> Stopping: stop
  Paused --> Stopping: stop
  Ready --> Stopping: stop
  Stopping --> Idle: resources released
  Error --> Preparing: retry/new output
  Error --> Idle: dismiss/release
```

## Orthogonal state

A single transport enum is insufficient. The aggregate snapshot also contains:

- queue state and current item
- playback mode (`DIRECT`, `STUDIO`)
- selected/active output
- source, DSP, and sink formats
- output truth status and evidence
- audio focus (`GRANTED`, `TRANSIENT_LOSS`, `LOSS`)
- route state (`ATTACHED`, `DETACHED`, `PERMISSION_REQUIRED`)
- service state
- pending operation sequence

## Transition rules

- Every command has a monotonic ID and returns accepted/rejected synchronously; completion is asynchronous.
- Stale native events with an older engine generation are ignored.
- `play` before ready records intent but does not bypass preparation.
- A seek coalesces pending seeks; only the newest target must complete.
- Mode changes prepare a new pipeline. Direct/Studio is never changed by toggling graph nodes in place.
- Output changes stop and drain the old backend, negotiate, then open the new backend. UI reports the transition rather than continuing under stale status.
- USB detach invalidates the backend immediately. Automatic fallback is used only if the user enabled it; otherwise enter recoverable `ERROR`.
- Audio focus transient loss pauses/ducks according to user policy. Ducking changes content and therefore invalidates a bit-perfect claim while active; Direct mode defaults to pause.

## Gapless

When the decoder knows the exact terminal frame, the next compatible track is decoded into a prepared queue. Encoder delay/padding metadata is honored where available. At the boundary:

- compatible source/output formats continue without backend restart;
- a required format change triggers a controlled reconfiguration and is not falsely called gapless;
- crossfade is a separate Studio-mode feature and disables Direct truth status.

## Error model

```kotlin
data class PlaybackError(
    val code: ErrorCode,
    val userMessageKey: String,
    val technicalDetail: String?,
    val recoverability: Recoverability,
    val suggestedActions: List<RecoveryAction>
)
```

No failure is silent. Examples include permission denied, unsupported exact format, device detached, decode failure, ring underrun, and storage access revoked. Technical details are sanitized before production logs.
