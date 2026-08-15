# Domain and data models

Models are immutable at module boundaries. IDs are opaque strings/UUIDs; database row IDs do not leak into the native core.

## Playback

```kotlin
enum class PlaybackMode { DIRECT, STUDIO }
enum class TransportState { IDLE, PREPARING, READY, PLAYING, PAUSED, SEEKING, STOPPING, ERROR }
enum class OutputTruthStatus {
    BIT_PERFECT_VERIFIED,
    DIRECT_OUTPUT,
    HARDWARE_RESAMPLING,
    SOFTWARE_RESAMPLING,
    DSP_ACTIVE,
    UNSUPPORTED
}

data class AudioFormat(
    val encoding: Encoding,
    val sampleRateHz: Int,
    val significantBits: Int,
    val containerBits: Int,
    val channels: Int,
    val channelMask: Long? = null
)

data class PlaybackSnapshot(
    val transport: TransportState,
    val mode: PlaybackMode,
    val mediaId: String?,
    val positionFrames: Long,
    val durationFrames: Long?,
    val sourceFormat: AudioFormat?,
    val outputFormat: AudioFormat?,
    val outputStatus: OutputTruthStatus,
    val statusEvidence: StatusEvidence,
    val error: PlaybackError? = null
)

data class StatusEvidence(
    val exclusivePath: Boolean,
    val sourceToSinkFormatExact: Boolean,
    val contentChangingStages: List<String>,
    val resampler: ResamplerState,
    val backendEvidence: List<String>
)
```

`BIT_PERFECT_VERIFIED` requires backend-specific evidence, exact source/sink representation, and an empty content-changing stage list. A policy function computes status; UI cannot set it.

## Output capabilities and negotiation

```kotlin
data class OutputDevice(
    val stableKey: String,
    val type: OutputType,
    val displayName: String,
    val capabilities: OutputCapabilities,
    val permission: PermissionState
)

data class OutputCapabilities(
    val formats: Set<AudioFormatPattern>,
    val dsdModes: Set<DsdMode>,
    val exclusiveAccess: Capability,
    val evidence: CapabilityEvidence
)

data class NegotiationResult(
    val source: AudioFormat,
    val selected: AudioFormat?,
    val conversion: ConversionPlan,
    val status: OutputTruthStatus,
    val reasons: List<ReasonCode>
)
```

Capabilities distinguish `SUPPORTED`, `UNSUPPORTED`, and `UNKNOWN`. Unknown is never treated as supported.

## DSP and presets

```kotlin
data class DspGraphConfig(
    val preampDb: Float,
    val personalEq: NodeConfig,
    val parametricEq: ParametricEqConfig,
    val dynamicEq: NodeConfig,
    val bass: NodeConfig,
    val harmonics: NodeConfig,
    val saturation: NodeConfig,
    val stereo: NodeConfig,
    val loudness: NodeConfig,
    val limiter: LimiterConfig
)

data class EqBand(
    val id: String,
    val enabled: Boolean,
    val type: FilterType,
    val frequencyHz: Float,
    val gainDb: Float,
    val q: Float
)

data class Preset(
    val id: String,
    val name: String,
    val schemaVersion: Int,
    val graph: DspGraphConfig,
    val createdAtEpochMs: Long,
    val modifiedAtEpochMs: Long
)
```

Validation occurs before native submission: finite values, Nyquist-safe frequencies for the active rate, Q/gain bounds, limiter enabled in Studio mode, and calculated headroom. Native code validates again at the trust boundary.

## Audiogram and compensation

```kotlin
enum class AudiogramKind { RELATIVE_THRESHOLD, CALIBRATED_AUDIOMETRIC }
enum class Ear { LEFT, RIGHT }

data class ThresholdPoint(
    val frequencyHz: Int,
    val level: Float,
    val confirmed: Boolean,
    val trialCount: Int
)

data class CalibrationReference(
    val equipmentId: String,
    val transducerId: String,
    val calibrationDateEpochMs: Long,
    val method: String,
    val referenceChecksum: String
)

data class Audiogram(
    val id: String,
    val kind: AudiogramKind,
    val left: List<ThresholdPoint>,
    val right: List<ThresholdPoint>,
    val calibration: CalibrationReference?,
    val testProtocolVersion: Int,
    val createdAtEpochMs: Long
)

data class CompensationProfile(
    val audiogramId: String,
    val targetCurveId: String,
    val leftFilters: List<EqBand>,
    val rightFilters: List<EqBand>,
    val maximumBoostDb: Float,
    val requiredPreampDb: Float,
    val limiterCeilingDbTp: Float
)
```

A calibrated profile is invalid without a complete calibration reference. The mapping pipeline is threshold smoothing -> conservative target -> safe gain cap -> headroom -> filter fit. Raw thresholds are never copied directly into EQ gain.

## Library, lyrics, metadata draft

```kotlin
data class Track(
    val id: String,
    val contentUri: String,
    val title: String,
    val artistId: String?,
    val albumId: String?,
    val discNumber: Int?,
    val trackNumber: Int?,
    val durationMs: Long?,
    val format: AudioFormat?,
    val favorite: Boolean
)

data class LyricLine(val timestampMs: Long, val text: String)
data class Lyrics(val trackId: String, val offsetMs: Long, val lines: List<LyricLine>)
data class MetadataDraft(val trackId: String, val baseRevision: Long, val fields: Map<String, String?>)
```

Metadata edits remain drafts until explicit save. Saving checks the source revision, writes safely when the format/provider permits it, and updates the index only after success.

## Batch processing

```kotlin
enum class BatchStatus { PENDING, PROCESSING, COMPLETED, FAILED, CANCELLED }
data class BatchJob(
    val id: String,
    val inputUri: String,
    val presetId: String,
    val outputFormat: ExportFormat,
    val outputUri: String,
    val status: BatchStatus,
    val progressPermille: Int,
    val errorCode: String?,
    val createdAtEpochMs: Long,
    val updatedAtEpochMs: Long
)
```

Progress is monotonic. Jobs are restartable where the encoder/container allows it; otherwise a partial temporary output is discarded safely and the job returns to pending/failed.
