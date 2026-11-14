package dev.morphwave.synth.model

import dev.morphwave.synth.engine.ParamRegistry

/** Built-in starting patch: four contrasting corner sounds plus useful macros and holds. */
object Factory {

    // Wavetable indices: 0 Basic, 1 PWM, 2 Sweep, 3 Vowels, 4 Sync, 5 Fold
    // Filter mode: 0 LP, 1 BP, 2 HP. LFO dest: 0 Pitch, 1 Position, 2 Cutoff, 3 Amp. LFO shape: 0 Sine, 1 Tri ...
    private val corners: List<Map<String, Float>> = listOf(
        // A: warm saw-ish lead
        mapOf(
            "osc1.table" to 0f, "osc1.position" to 0.6f, "osc1.level" to 0.8f,
            "osc2.level" to 0f,
            "filter.cutoff" to 2800f, "filter.reso" to 0.25f, "filter.envAmt" to 0.35f,
            "amp.attack" to 0.005f, "amp.decay" to 0.3f, "amp.sustain" to 0.8f, "amp.release" to 0.3f,
            "reverb.mix" to 0.15f,
        ),
        // B: bright sync pluck with echoes
        mapOf(
            "osc1.table" to 4f, "osc1.position" to 0.45f, "osc1.level" to 0.8f,
            "osc2.table" to 2f, "osc2.position" to 0.7f, "osc2.octave" to 1f, "osc2.level" to 0.35f,
            "filter.cutoff" to 900f, "filter.reso" to 0.55f, "filter.envAmt" to 0.7f,
            "fenv.decay" to 0.25f, "fenv.sustain" to 0.1f,
            "amp.attack" to 0.002f, "amp.decay" to 0.6f, "amp.sustain" to 0.25f, "amp.release" to 0.4f,
            "delay.mix" to 0.3f, "delay.time" to 0.3f, "delay.feedback" to 0.4f, "reverb.mix" to 0.2f,
        ),
        // C: slow vowel pad
        mapOf(
            "osc1.table" to 3f, "osc1.position" to 0.4f, "osc1.level" to 0.7f,
            "osc2.table" to 3f, "osc2.position" to 0.85f, "osc2.detune" to 12f, "osc2.level" to 0.6f,
            "filter.cutoff" to 5000f, "filter.reso" to 0.15f, "filter.envAmt" to 0.1f,
            "amp.attack" to 0.6f, "amp.decay" to 1.0f, "amp.sustain" to 0.9f, "amp.release" to 1.8f,
            "lfo.dest" to 1f, "lfo.rate" to 0.3f, "lfo.depth" to 0.35f,
            "reverb.mix" to 0.45f, "reverb.size" to 0.75f,
        ),
        // D: driven PWM wobble bass
        mapOf(
            "osc1.table" to 1f, "osc1.position" to 0.7f, "osc1.octave" to -1f, "osc1.level" to 0.8f,
            "osc2.table" to 5f, "osc2.position" to 0.3f, "osc2.octave" to -1f, "osc2.level" to 0.35f,
            "filter.cutoff" to 450f, "filter.reso" to 0.5f, "filter.drive" to 0.5f, "filter.envAmt" to 0.3f,
            "amp.attack" to 0.003f, "amp.decay" to 0.4f, "amp.sustain" to 0.85f, "amp.release" to 0.2f,
            "lfo.dest" to 2f, "lfo.shape" to 1f, "lfo.rate" to 3f, "lfo.depth" to 0.3f,
            "reverb.mix" to 0.08f,
        ),
    )

    fun snapshots(reg: ParamRegistry): List<FloatArray> = corners.map { overrides ->
        FloatArray(reg.params.size) { id -> reg.params[id].default }.also { values ->
            overrides.forEach { (key, v) -> values[reg[key].id] = reg[key].clamp(v) }
        }
    }

    /**
     * Default matrix: the routings that used to be hard-wired (mod wheel -> vibrato depth,
     * aftertouch -> filter) plus velocity -> morph X, so harder notes lean towards corner B.
     */
    fun routes(reg: ParamRegistry): List<ModRoute> = listOf(
        ModRoute(2, reg["lfo.depth"].id, 1f),
        ModRoute(3, reg["filter.cutoff"].id, 0.2f),
        ModRoute(0, Matrix.MORPH_X, 0.3f),
    )

    fun slots(reg: ParamRegistry): List<MacroSlot> {
        fun a(key: String, amount: Float) = MacroAssign(reg[key].id, amount)
        val octave = 1f / 6f       // one octave step on a -3..+3 knob
        val lfoToCutoff = 2f / 3f  // Pitch(0) -> Cutoff(2) on a 0..3 knob
        return listOf(
            MacroSlot("Bright", listOf(a("filter.cutoff", 0.4f), a("filter.envAmt", 0.2f), a("filter.reso", 0.1f))),
            MacroSlot("Motion", listOf(a("lfo.depth", 0.5f), a("osc1.position", 0.3f), a("osc2.position", -0.3f))),
            MacroSlot("Space", listOf(a("reverb.mix", 0.5f), a("reverb.size", 0.3f), a("delay.mix", 0.4f))),
            MacroSlot("Grit", listOf(a("filter.drive", 0.8f), a("filter.reso", 0.25f))),
            MacroSlot("Open", listOf(a("filter.cutoff", 0.5f), a("filter.reso", 0.2f))),
            MacroSlot("Wobble", listOf(a("lfo.dest", lfoToCutoff), a("lfo.depth", 0.6f), a("lfo.rate", 0.15f))),
            MacroSlot("Oct +1", listOf(a("osc1.octave", octave), a("osc2.octave", octave))),
            MacroSlot("Freeze", listOf(a("reverb.size", 1f), a("reverb.mix", 0.6f), a("amp.release", 0.5f))),
        )
    }
}
