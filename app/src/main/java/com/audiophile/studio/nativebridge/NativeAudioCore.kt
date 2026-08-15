package com.audiophile.studio.nativebridge

data class WavInspection(
    val errorCode: Int,
    val sampleRateHz: Int,
    val channels: Int,
    val significantBits: Int,
    val containerBits: Int,
    val frameCount: Long,
) {
    val isSupported: Boolean get() = errorCode == 0
    val displayFormat: String
        get() = if (isSupported) "$significantBits-bit / ${sampleRateHz / 1000.0} kHz · ${channels}ch" else "WAV error $errorCode"
}

object NativeAudioCore {
    init {
        System.loadLibrary("audio_core")
    }

    fun version(): String = nativeCoreVersion()

    fun inspectWav(fd: Int, startOffset: Long, declaredLength: Long): WavInspection {
        val values = nativeInspectWav(fd, startOffset, declaredLength)
        require(values.size == 6) { "Invalid native WAV inspection result" }
        return WavInspection(
            errorCode = values[0].toInt(),
            sampleRateHz = values[1].toInt(),
            channels = values[2].toInt(),
            significantBits = values[3].toInt(),
            containerBits = values[4].toInt(),
            frameCount = values[5],
        )
    }

    private external fun nativeCoreVersion(): String
    private external fun nativeInspectWav(fd: Int, startOffset: Long, declaredLength: Long): LongArray
}
