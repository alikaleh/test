package com.audiophile.studio.domain.audio

import kotlin.test.Test
import kotlin.test.assertEquals

class OutputTruthPolicyTest {
    private val verified = StatusEvidence(
        outputSupported = true,
        exclusivePathVerified = true,
        transferConfigured = true,
        sourceToSinkFormatExact = true,
        resampler = ResamplerState.OFF,
    )

    @Test
    fun `verified direct path may be bit perfect`() {
        assertEquals(
            OutputTruthStatus.BIT_PERFECT_VERIFIED,
            OutputTruthPolicy.evaluate(PlaybackMode.DIRECT, verified),
        )
    }

    @Test
    fun `studio mode is always reported as DSP active`() {
        assertEquals(
            OutputTruthStatus.DSP_ACTIVE,
            OutputTruthPolicy.evaluate(PlaybackMode.STUDIO, verified),
        )
    }

    @Test
    fun `content changing stage disqualifies direct bit perfect status`() {
        val withGain = verified.copy(contentChangingStages = setOf("pre-gain"))
        assertEquals(OutputTruthStatus.DSP_ACTIVE, OutputTruthPolicy.evaluate(PlaybackMode.DIRECT, withGain))
    }

    @Test
    fun `unknown resampling cannot be called bit perfect`() {
        val unknown = verified.copy(resampler = ResamplerState.UNKNOWN)
        assertEquals(OutputTruthStatus.DIRECT_OUTPUT, OutputTruthPolicy.evaluate(PlaybackMode.DIRECT, unknown))
    }

    @Test
    fun `unsupported output takes precedence`() {
        val unsupported = verified.copy(outputSupported = false)
        assertEquals(OutputTruthStatus.UNSUPPORTED, OutputTruthPolicy.evaluate(PlaybackMode.DIRECT, unsupported))
    }
}
