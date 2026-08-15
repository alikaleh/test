package com.audiophile.studio.domain.audio

/** The only component allowed to derive the user-visible output truth status. */
object OutputTruthPolicy {
    fun evaluate(mode: PlaybackMode, evidence: StatusEvidence): OutputTruthStatus {
        if (!evidence.outputSupported) return OutputTruthStatus.UNSUPPORTED

        if (mode == PlaybackMode.STUDIO || evidence.contentChangingStages.isNotEmpty()) {
            return OutputTruthStatus.DSP_ACTIVE
        }

        return when (evidence.resampler) {
            ResamplerState.SOFTWARE -> OutputTruthStatus.SOFTWARE_RESAMPLING
            ResamplerState.HARDWARE -> OutputTruthStatus.HARDWARE_RESAMPLING
            ResamplerState.UNKNOWN -> OutputTruthStatus.DIRECT_OUTPUT
            ResamplerState.OFF -> {
                val verified = evidence.exclusivePathVerified &&
                    evidence.transferConfigured &&
                    evidence.sourceToSinkFormatExact
                if (verified) OutputTruthStatus.BIT_PERFECT_VERIFIED
                else OutputTruthStatus.DIRECT_OUTPUT
            }
        }
    }
}
