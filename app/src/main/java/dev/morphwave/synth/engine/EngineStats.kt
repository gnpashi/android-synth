package dev.morphwave.synth.engine

/** Mirrors the float array layout returned by nativeGetStats(). */
data class EngineStats(
    val sampleRate: Int = 0,
    val framesPerBurst: Int = 0,
    val bufferSize: Int = 0,
    val bufferCapacity: Int = 0,
    val exclusive: Boolean = false,
    val aaudio: Boolean = false,
    val latencyMs: Float = -1f,
    val xruns: Int = 0,
    val cpuLoad: Float = 0f,
    val midiEvents: Int = 0,
    val activeNote: Int = -1,
    val running: Boolean = false,
    val activeVoices: Int = 0,
) {
    /** Buffer latency only (what we control); the hardware adds a little on top. */
    val bufferMs: Float get() = if (sampleRate > 0) bufferSize * 1000f / sampleRate else 0f

    companion object {
        fun from(a: FloatArray) = EngineStats(
            sampleRate = a[0].toInt(),
            framesPerBurst = a[1].toInt(),
            bufferSize = a[2].toInt(),
            bufferCapacity = a[3].toInt(),
            exclusive = a[4] > 0.5f,
            aaudio = a[5] > 0.5f,
            latencyMs = a[6],
            xruns = a[7].toInt(),
            cpuLoad = a[8],
            midiEvents = a[9].toInt(),
            activeNote = a[10].toInt(),
            running = a[11] > 0.5f,
            activeVoices = a[12].toInt(),
        )
    }
}
