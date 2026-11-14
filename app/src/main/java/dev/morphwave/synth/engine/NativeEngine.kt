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

    /** values indexed by param id. corner: 0=A top-left, 1=B top-right, 2=C bottom-left, 3=D bottom-right */
    external fun nativeSetSnapshot(corner: Int, values: FloatArray)
    /** Applies the blend of the 4 snapshots at (x, y), both 0..1. */
    external fun nativeSetMorph(x: Float, y: Float)
    /** slot 0-3 = macro knobs, 4-7 = hold buttons; value 0..1 */
    external fun nativeSetMacro(slot: Int, value: Float)
    /** paramId -1 clears the assignment; amount is a normalized offset -1..1 */
    external fun nativeSetMacroAssign(slot: Int, index: Int, paramId: Int, amount: Float)

    /** Mod matrix row. source < 0 clears it. dest: param id, 1000 = morph X, 1001 = morph Y. */
    external fun nativeSetModRoute(row: Int, source: Int, dest: Int, amount: Float)

    /** Arms MIDI learn: the next CC is mapped to this target. targetType < 0 cancels. */
    external fun nativeSetLearn(targetType: Int, targetId: Int)
    /** Sets (or with targetType < 0 clears) the mapping of one CC number. */
    external fun nativeSetCcMap(cc: Int, targetType: Int, targetId: Int)
    /** Engine -> UI updates, flat groups of 5: kind, id, value, cc, targetType. */
    external fun nativePollUpdates(): FloatArray
    /** Effective values for the visualisations (see SynthCore::Viz). */
    external fun nativeGetViz(): FloatArray
    /** One normalised cycle of the current oscillator mix. */
    external fun nativeGetWaveform(points: Int): FloatArray
    external fun nativeGetParamTable(): String
    external fun nativeGetWavetableNames(): Array<String>
    external fun nativeGetStats(): FloatArray
    external fun nativeOpenMidi(device: MidiDevice, port: Int): Boolean
    external fun nativeCloseMidi()
}
