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

/** Morph pad corners: A top-left, B top-right, C bottom-left, D bottom-right. */
object Corners {
    val names = listOf("A", "B", "C", "D")
    val positions = listOf(0f to 0f, 1f to 0f, 0f to 1f, 1f to 1f)
}
