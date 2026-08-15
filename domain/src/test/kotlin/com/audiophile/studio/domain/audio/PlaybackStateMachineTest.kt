package com.audiophile.studio.domain.audio

import kotlin.test.Test
import kotlin.test.assertEquals
import kotlin.test.assertFalse
import kotlin.test.assertTrue

class PlaybackStateMachineTest {
    private val format = AudioFormat(SampleEncoding.PCM_SIGNED_INTEGER, 96_000, 24, 32, 2)
    private val evidence = StatusEvidence(true, true, true, true, resampler = ResamplerState.OFF)

    @Test
    fun `prepare ready play pause flow`() {
        val preparing = PlaybackStateMachine.reduce(
            PlaybackSnapshot(),
            PlaybackEvent.Prepare("track-1", PlaybackMode.DIRECT),
        )
        assertTrue(preparing.accepted)
        assertEquals(TransportState.PREPARING, preparing.snapshot.transport)

        val ready = PlaybackStateMachine.reduce(
            preparing.snapshot,
            PlaybackEvent.Prepared(preparing.snapshot.generation, format, format, evidence, 960_000),
        )
        assertEquals(TransportState.READY, ready.snapshot.transport)
        assertEquals(OutputTruthStatus.BIT_PERFECT_VERIFIED, ready.snapshot.outputStatus)

        val playing = PlaybackStateMachine.reduce(ready.snapshot, PlaybackEvent.Play)
        assertEquals(TransportState.PLAYING, playing.snapshot.transport)
        assertEquals(TransportState.PAUSED, PlaybackStateMachine.reduce(playing.snapshot, PlaybackEvent.Pause).snapshot.transport)
    }

    @Test
    fun `stale native completion is rejected`() {
        val state = PlaybackSnapshot(generation = 4, transport = TransportState.PREPARING)
        val result = PlaybackStateMachine.reduce(state, PlaybackEvent.Prepared(3, format, format, evidence, null))
        assertFalse(result.accepted)
        assertEquals(state, result.snapshot)
    }

    @Test
    fun `seek restores previous playing intent`() {
        val playing = PlaybackSnapshot(
            generation = 2,
            transport = TransportState.PLAYING,
            durationFrames = 1000,
        )
        val seeking = PlaybackStateMachine.reduce(playing, PlaybackEvent.Seek(500)).snapshot
        assertEquals(TransportState.SEEKING, seeking.transport)
        val completed = PlaybackStateMachine.reduce(seeking, PlaybackEvent.SeekCompleted(2, 500)).snapshot
        assertEquals(TransportState.PLAYING, completed.transport)
        assertEquals(500L, completed.positionFrames)
    }
}
