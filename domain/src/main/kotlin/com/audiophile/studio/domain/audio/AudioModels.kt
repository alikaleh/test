package com.audiophile.studio.domain.audio

enum class PlaybackMode { DIRECT, STUDIO }
enum class TransportState { IDLE, PREPARING, READY, PLAYING, PAUSED, SEEKING, STOPPING, ERROR }
enum class OutputTruthStatus {
    BIT_PERFECT_VERIFIED,
    DIRECT_OUTPUT,
    HARDWARE_RESAMPLING,
    SOFTWARE_RESAMPLING,
    DSP_ACTIVE,
    UNSUPPORTED,
}
enum class SampleEncoding { PCM_SIGNED_INTEGER, PCM_FLOAT, DSD }
enum class ResamplerState { OFF, SOFTWARE, HARDWARE, UNKNOWN }

data class AudioFormat(
    val encoding: SampleEncoding,
    val sampleRateHz: Int,
    val significantBits: Int,
    val containerBits: Int,
    val channels: Int,
) {
    init {
        require(sampleRateHz > 0) { "Sample rate must be positive" }
        require(channels > 0) { "Channel count must be positive" }
        require(significantBits > 0) { "Significant bit count must be positive" }
        require(containerBits >= significantBits) { "Container cannot be narrower than content" }
    }
}

data class StatusEvidence(
    val outputSupported: Boolean,
    val exclusivePathVerified: Boolean,
    val transferConfigured: Boolean,
    val sourceToSinkFormatExact: Boolean,
    val contentChangingStages: Set<String> = emptySet(),
    val resampler: ResamplerState = ResamplerState.UNKNOWN,
    val backendEvidence: List<String> = emptyList(),
)

data class PlaybackError(
    val code: String,
    val userMessage: String,
    val technicalDetail: String? = null,
    val recoverable: Boolean,
)

data class PlaybackSnapshot(
    val generation: Long = 0,
    val transport: TransportState = TransportState.IDLE,
    val mode: PlaybackMode = PlaybackMode.DIRECT,
    val mediaId: String? = null,
    val positionFrames: Long = 0,
    val durationFrames: Long? = null,
    val sourceFormat: AudioFormat? = null,
    val outputFormat: AudioFormat? = null,
    val outputStatus: OutputTruthStatus = OutputTruthStatus.UNSUPPORTED,
    val statusEvidence: StatusEvidence = StatusEvidence(
        outputSupported = false,
        exclusivePathVerified = false,
        transferConfigured = false,
        sourceToSinkFormatExact = false,
    ),
    val resumeAfterSeek: Boolean = false,
    val error: PlaybackError? = null,
)
