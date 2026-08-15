package com.audiophile.studio.domain.audio

sealed interface PlaybackEvent {
    data class Prepare(val mediaId: String, val mode: PlaybackMode) : PlaybackEvent
    data class Prepared(
        val generation: Long,
        val sourceFormat: AudioFormat,
        val outputFormat: AudioFormat,
        val evidence: StatusEvidence,
        val durationFrames: Long?,
    ) : PlaybackEvent
    data object Play : PlaybackEvent
    data object Pause : PlaybackEvent
    data class Seek(val frame: Long) : PlaybackEvent
    data class SeekCompleted(val generation: Long, val frame: Long) : PlaybackEvent
    data object Stop : PlaybackEvent
    data class Stopped(val generation: Long) : PlaybackEvent
    data class Failed(val generation: Long, val error: PlaybackError) : PlaybackEvent
    data object Retry : PlaybackEvent
}

data class TransitionResult(
    val snapshot: PlaybackSnapshot,
    val accepted: Boolean,
    val rejectionReason: String? = null,
)

object PlaybackStateMachine {
    fun reduce(state: PlaybackSnapshot, event: PlaybackEvent): TransitionResult = when (event) {
        is PlaybackEvent.Prepare -> {
            if (state.transport !in setOf(TransportState.IDLE, TransportState.ERROR)) {
                state.rejected("Prepare requires IDLE or ERROR")
            } else {
                state.accepted(
                    state.copy(
                        generation = state.generation + 1,
                        transport = TransportState.PREPARING,
                        mode = event.mode,
                        mediaId = event.mediaId,
                        positionFrames = 0,
                        sourceFormat = null,
                        outputFormat = null,
                        outputStatus = OutputTruthStatus.UNSUPPORTED,
                        error = null,
                    ),
                )
            }
        }

        is PlaybackEvent.Prepared -> {
            if (state.transport != TransportState.PREPARING || event.generation != state.generation) {
                state.rejected("Stale or unexpected prepared event")
            } else {
                state.accepted(
                    state.copy(
                        transport = TransportState.READY,
                        sourceFormat = event.sourceFormat,
                        outputFormat = event.outputFormat,
                        durationFrames = event.durationFrames,
                        statusEvidence = event.evidence,
                        outputStatus = OutputTruthPolicy.evaluate(state.mode, event.evidence),
                    ),
                )
            }
        }

        PlaybackEvent.Play -> when (state.transport) {
            TransportState.READY, TransportState.PAUSED -> state.accepted(state.copy(transport = TransportState.PLAYING))
            else -> state.rejected("Play requires READY or PAUSED")
        }

        PlaybackEvent.Pause -> if (state.transport == TransportState.PLAYING) {
            state.accepted(state.copy(transport = TransportState.PAUSED))
        } else {
            state.rejected("Pause requires PLAYING")
        }

        is PlaybackEvent.Seek -> {
            if (state.transport !in setOf(TransportState.PLAYING, TransportState.PAUSED)) {
                state.rejected("Seek requires PLAYING or PAUSED")
            } else if (event.frame < 0 || state.durationFrames?.let { event.frame > it } == true) {
                state.rejected("Seek target is outside the media timeline")
            } else {
                state.accepted(
                    state.copy(
                        transport = TransportState.SEEKING,
                        resumeAfterSeek = state.transport == TransportState.PLAYING,
                    ),
                )
            }
        }

        is PlaybackEvent.SeekCompleted -> {
            if (state.transport != TransportState.SEEKING || event.generation != state.generation) {
                state.rejected("Stale or unexpected seek completion")
            } else {
                state.accepted(
                    state.copy(
                        transport = if (state.resumeAfterSeek) TransportState.PLAYING else TransportState.PAUSED,
                        positionFrames = event.frame,
                        resumeAfterSeek = false,
                    ),
                )
            }
        }

        PlaybackEvent.Stop -> if (state.transport in setOf(
                TransportState.PREPARING,
                TransportState.READY,
                TransportState.PLAYING,
                TransportState.PAUSED,
                TransportState.SEEKING,
                TransportState.ERROR,
            )
        ) {
            state.accepted(state.copy(transport = TransportState.STOPPING))
        } else {
            state.rejected("Nothing to stop")
        }

        is PlaybackEvent.Stopped -> {
            if (state.transport != TransportState.STOPPING || event.generation != state.generation) {
                state.rejected("Stale or unexpected stopped event")
            } else {
                PlaybackSnapshot(generation = state.generation).let(state::accepted)
            }
        }

        is PlaybackEvent.Failed -> {
            if (event.generation != state.generation || state.transport == TransportState.IDLE) {
                state.rejected("Stale or unexpected failure")
            } else {
                state.accepted(state.copy(transport = TransportState.ERROR, error = event.error))
            }
        }

        PlaybackEvent.Retry -> {
            if (state.transport != TransportState.ERROR || !state.error.orRecoverable()) {
                state.rejected("Error is not recoverable")
            } else {
                state.accepted(
                    state.copy(
                        generation = state.generation + 1,
                        transport = TransportState.PREPARING,
                        error = null,
                    ),
                )
            }
        }
    }

    private fun PlaybackSnapshot.accepted(next: PlaybackSnapshot) = TransitionResult(next, accepted = true)
    private fun PlaybackSnapshot.rejected(reason: String) = TransitionResult(this, accepted = false, rejectionReason = reason)
    private fun PlaybackError?.orRecoverable() = this?.recoverable == true
}
