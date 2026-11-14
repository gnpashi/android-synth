package dev.morphwave.synth.engine

import android.media.midi.MidiDevice

/**
 * Thin JNI wrapper around the C++ engine. All calls are cheap and non-blocking for the audio
 * thread: parameter and note calls only push into a lock-free queue.
 *
 * Threading: setParam / noteOn / noteOff must be called from the main thread only (the native
 * UI queue is single-producer).
 */
object NativeEngine {
    init {
        System.loadLibrary("morphwave")
    }

    external fun nativeCreate()
    external fun nativeStart(): Boolean
    external fun nativeStop()
    external fun nativeSetParam(id: Int, value: Float)
    external fun nativeNoteOn(note: Int, velocity: Int)
    external fun nativeNoteOff(note: Int)
    external fun nativeAllNotesOff()
    external fun nativeGetParamTable(): String
    external fun nativeGetWavetableNames(): Array<String>
    external fun nativeGetStats(): FloatArray
    external fun nativeOpenMidi(device: MidiDevice, port: Int): Boolean
    external fun nativeCloseMidi()
}
