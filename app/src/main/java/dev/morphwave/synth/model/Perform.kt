package dev.morphwave.synth.model

/** One parameter driven by a macro / hold slot. amount is a normalized (knob-space) offset -1..1. */
data class MacroAssign(val paramId: Int, val amount: Float)

data class MacroSlot(val name: String, val assigns: List<MacroAssign>)

object Slots {
    const val MACROS = 4
    const val HOLDS = 4
    const val TOTAL = MACROS + HOLDS
    const val MAX_ASSIGNS = 8

    fun label(slot: Int) = if (slot < MACROS) "M${slot + 1}" else "H${slot - MACROS + 1}"
}

/**
 * One mod-matrix row: source -> destination (param id, or [Matrix.MORPH_X] / [Matrix.MORPH_Y]).
 * amount is -1..1 of the destination's knob range (or of the pad width for morph).
 */
data class ModRoute(val source: Int, val dest: Int, val amount: Float)

object Matrix {
    const val ROWS = 8
    const val MORPH_X = 1000
    const val MORPH_Y = 1001

    // Must match SynthCore::ModSource. Velocity and Key act per note.
    val sources = listOf("Velocity", "Key", "Mod wheel", "Aftertouch", "LFO", "Pitch bend")
    val sourceKeys = listOf("velocity", "key", "modwheel", "aftertouch", "lfo", "bend")
}

/** Morph pad corners: A top-left, B top-right, C bottom-left, D bottom-right. */
object Corners {
    val names = listOf("A", "B", "C", "D")
    val positions = listOf(0f to 0f, 1f to 0f, 0f to 1f, 1f to 1f)
}
