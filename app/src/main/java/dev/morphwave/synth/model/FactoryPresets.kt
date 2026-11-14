package dev.morphwave.synth.model

import dev.morphwave.synth.data.Patch
import dev.morphwave.synth.engine.ParamRegistry

/**
 * Built-in presets. Each one is a shared base sound, four corner variations for the morph pad,
 * global performance settings (voice mode, velocity curve) and its own mod-matrix routings.
 *
 * Cheat sheet — tables: 0 Basic (sine→tri→saw→square), 1 PWM, 2 Sweep, 3 Vowels, 4 Sync, 5 Fold.
 * Filter mode: 0 LP, 1 BP, 2 HP. LFO shape: 0 Sine 1 Tri 2 Saw 3 Square 4 S&H.
 * LFO target: 0 Pitch 1 Position 2 Cutoff 3 Amp. Voice mode: 0 Poly 1 Mono 2 Legato.
 */
object FactoryPresets {

    private class Def(
        val name: String,
        val base: Map<String, Float>,
        val corners: List<Map<String, Float>>,          // A, B, C, D (applied on top of base)
        val global: Map<String, Float> = emptyMap(),    // non-morphing settings
        val routes: (ParamRegistry) -> List<ModRoute>,
    )

    private fun r(src: Int, reg: ParamRegistry, key: String, amount: Float) = ModRoute(src, reg[key].id, amount)
    private const val VEL = 0
    private const val KEY = 1
    private const val WHEEL = 2
    private const val AT = 3
    private const val LFO = 4

    private val defs = listOf(
        Def(
            "Morph Init",
            base = emptyMap(),
            corners = listOf(
                mapOf("osc1.table" to 0f, "osc1.position" to 0.6f, "filter.cutoff" to 2800f, "filter.reso" to 0.25f,
                    "filter.envAmt" to 0.35f, "reverb.mix" to 0.15f),
                mapOf("osc1.table" to 4f, "osc1.position" to 0.45f, "osc2.table" to 2f, "osc2.position" to 0.7f,
                    "osc2.octave" to 1f, "osc2.level" to 0.35f, "filter.cutoff" to 900f, "filter.reso" to 0.55f,
                    "filter.envAmt" to 0.7f, "fenv.decay" to 0.25f, "fenv.sustain" to 0.1f, "amp.attack" to 0.002f,
                    "amp.decay" to 0.6f, "amp.sustain" to 0.25f, "amp.release" to 0.4f, "delay.mix" to 0.3f,
                    "delay.time" to 0.3f, "delay.feedback" to 0.4f, "reverb.mix" to 0.2f),
                mapOf("osc1.table" to 3f, "osc1.position" to 0.4f, "osc1.level" to 0.7f, "osc2.table" to 3f,
                    "osc2.position" to 0.85f, "osc2.detune" to 12f, "osc2.level" to 0.6f, "filter.cutoff" to 5000f,
                    "filter.reso" to 0.15f, "filter.envAmt" to 0.1f, "amp.attack" to 0.6f, "amp.decay" to 1f,
                    "amp.sustain" to 0.9f, "amp.release" to 1.8f, "lfo.dest" to 1f, "lfo.rate" to 0.3f,
                    "lfo.depth" to 0.35f, "reverb.mix" to 0.45f, "reverb.size" to 0.75f),
                mapOf("osc1.table" to 1f, "osc1.position" to 0.7f, "osc1.octave" to -1f, "osc2.table" to 5f,
                    "osc2.position" to 0.3f, "osc2.octave" to -1f, "osc2.level" to 0.35f, "filter.cutoff" to 450f,
                    "filter.reso" to 0.5f, "filter.drive" to 0.5f, "filter.envAmt" to 0.3f, "amp.attack" to 0.003f,
                    "amp.decay" to 0.4f, "amp.sustain" to 0.85f, "amp.release" to 0.2f, "lfo.dest" to 2f,
                    "lfo.shape" to 1f, "lfo.rate" to 3f, "lfo.depth" to 0.3f, "reverb.mix" to 0.08f),
            ),
            routes = { Factory.routes(it) },
        ),
        Def(
            "Velvet Pad",
            base = mapOf("osc1.table" to 0f, "osc1.position" to 0.4f, "osc2.table" to 0f, "osc2.position" to 0.67f,
                "osc2.detune" to 9f, "osc2.level" to 0.5f, "osc1.level" to 0.6f, "filter.cutoff" to 1800f,
                "filter.reso" to 0.15f, "filter.envAmt" to 0.15f, "amp.attack" to 0.8f, "amp.decay" to 1.5f,
                "amp.sustain" to 0.85f, "amp.release" to 2.5f, "reverb.mix" to 0.45f, "reverb.size" to 0.8f,
                "lfo.rate" to 0.25f),
            corners = listOf(
                emptyMap(),
                mapOf("osc1.table" to 2f, "osc1.position" to 0.6f, "filter.cutoff" to 5500f),
                mapOf("osc1.table" to 3f, "osc1.position" to 0.3f, "lfo.dest" to 1f, "lfo.depth" to 0.3f),
                mapOf("osc1.table" to 1f, "osc1.position" to 0.5f, "osc2.octave" to 1f, "osc2.detune" to 15f,
                    "delay.mix" to 0.25f, "delay.time" to 0.45f),
            ),
            routes = { listOf(r(WHEEL, it, "lfo.depth", 1f), r(VEL, it, "filter.cutoff", 0.25f),
                ModRoute(AT, Matrix.MORPH_Y, 0.5f)) },
        ),
        Def(
            "Glide Lead",
            base = mapOf("osc1.table" to 0f, "osc1.position" to 0.67f, "osc2.table" to 0f, "osc2.position" to 0.67f,
                "osc2.detune" to -7f, "osc2.level" to 0.5f, "filter.cutoff" to 2500f, "filter.reso" to 0.3f,
                "filter.envAmt" to 0.4f, "amp.attack" to 0.005f, "amp.sustain" to 0.9f, "amp.release" to 0.25f,
                "voice.glide" to 0.12f, "lfo.rate" to 5.5f, "delay.mix" to 0.2f, "delay.time" to 0.375f,
                "reverb.mix" to 0.18f),
            corners = listOf(
                emptyMap(),
                mapOf("osc1.table" to 4f, "osc1.position" to 0.5f, "filter.cutoff" to 4000f),
                mapOf("osc1.table" to 5f, "osc1.position" to 0.4f, "filter.drive" to 0.4f),
                mapOf("osc1.table" to 1f, "osc1.position" to 0.8f, "osc2.octave" to 1f, "osc2.level" to 0.35f),
            ),
            global = mapOf("voice.mode" to 2f),
            routes = { listOf(r(WHEEL, it, "lfo.depth", 1f), r(AT, it, "filter.cutoff", 0.3f),
                ModRoute(VEL, Matrix.MORPH_X, 0.4f)) },
        ),
        Def(
            "Acid Mono",
            base = mapOf("osc1.table" to 0f, "osc1.position" to 0.67f, "osc1.octave" to -1f, "filter.cutoff" to 300f,
                "filter.reso" to 0.75f, "filter.envAmt" to 0.7f, "filter.drive" to 0.4f, "filter.keyTrack" to 0.3f,
                "fenv.decay" to 0.18f, "fenv.sustain" to 0f, "amp.attack" to 0.002f, "amp.decay" to 0.3f,
                "amp.sustain" to 0.6f, "amp.release" to 0.08f, "voice.glide" to 0.06f, "delay.mix" to 0.2f,
                "delay.time" to 0.28f, "reverb.mix" to 0.05f),
            corners = listOf(
                emptyMap(),
                mapOf("osc1.position" to 1f),
                mapOf("filter.cutoff" to 600f, "filter.reso" to 0.85f, "filter.drive" to 0.7f),
                mapOf("osc1.table" to 4f, "osc1.position" to 0.3f, "fenv.decay" to 0.35f),
            ),
            global = mapOf("voice.mode" to 1f),
            routes = { listOf(r(VEL, it, "filter.envAmt", 0.3f), ModRoute(VEL, Matrix.MORPH_Y, 0.5f),
                r(WHEEL, it, "filter.cutoff", 0.4f)) },
        ),
        Def(
            "Glass Keys",
            base = mapOf("osc1.table" to 0f, "osc1.position" to 0f, "osc2.table" to 2f, "osc2.position" to 0.5f,
                "osc2.octave" to 2f, "osc2.level" to 0.25f, "filter.cutoff" to 3000f, "filter.envAmt" to 0.4f,
                "fenv.decay" to 0.5f, "fenv.sustain" to 0.2f, "amp.attack" to 0.002f, "amp.decay" to 1.5f,
                "amp.sustain" to 0.2f, "amp.release" to 0.8f, "reverb.mix" to 0.3f),
            corners = listOf(
                emptyMap(),
                mapOf("osc1.table" to 5f, "osc1.position" to 0.5f),
                mapOf("osc1.table" to 3f, "osc1.position" to 0.9f),
                mapOf("osc1.table" to 2f, "osc1.position" to 0.3f, "osc2.octave" to 1f),
            ),
            routes = { listOf(r(VEL, it, "osc2.level", 0.5f), ModRoute(VEL, Matrix.MORPH_X, 0.35f),
                r(KEY, it, "filter.cutoff", 0.2f), r(WHEEL, it, "lfo.depth", 0.6f)) },
        ),
        Def(
            "Vowel Choir",
            base = mapOf("osc1.table" to 3f, "osc2.table" to 3f, "osc2.detune" to 10f, "osc1.detune" to -10f,
                "osc2.level" to 0.6f, "osc1.level" to 0.7f, "filter.cutoff" to 6000f, "filter.envAmt" to 0f,
                "amp.attack" to 0.3f, "amp.sustain" to 1f, "amp.release" to 1.2f, "lfo.dest" to 0f,
                "lfo.rate" to 5f, "lfo.depth" to 0.08f, "reverb.mix" to 0.4f, "reverb.size" to 0.7f),
            corners = listOf(
                mapOf("osc1.position" to 0f, "osc2.position" to 0f),
                mapOf("osc1.position" to 0.25f, "osc2.position" to 0.25f),
                mapOf("osc1.position" to 0.5f, "osc2.position" to 0.5f),
                mapOf("osc1.position" to 1f, "osc2.position" to 1f),
            ),
            routes = { listOf(ModRoute(AT, Matrix.MORPH_X, 0.5f), r(WHEEL, it, "lfo.depth", 0.6f),
                r(VEL, it, "amp.attack", -0.2f)) },
        ),
        Def(
            "Sync Screamer",
            base = mapOf("osc1.table" to 4f, "osc2.table" to 0f, "osc2.position" to 0.67f, "osc2.octave" to -1f,
                "osc2.level" to 0.3f, "filter.cutoff" to 5000f, "filter.reso" to 0.2f, "filter.drive" to 0.3f,
                "amp.sustain" to 1f, "amp.release" to 0.2f, "voice.glide" to 0.05f, "lfo.rate" to 6f,
                "delay.mix" to 0.25f, "delay.time" to 0.33f),
            corners = listOf(
                mapOf("osc1.position" to 0.1f),
                mapOf("osc1.position" to 0.5f),
                mapOf("osc1.position" to 0.8f, "filter.drive" to 0.6f),
                mapOf("osc1.position" to 1f, "filter.mode" to 1f, "filter.cutoff" to 2500f, "filter.reso" to 0.5f),
            ),
            global = mapOf("voice.mode" to 2f),
            routes = { listOf(r(VEL, it, "osc1.position", 0.4f), r(AT, it, "osc1.position", 0.3f),
                r(WHEEL, it, "lfo.depth", 1f)) },
        ),
        Def(
            "PWM Strings",
            base = mapOf("osc1.table" to 1f, "osc2.table" to 1f, "osc1.detune" to -12f, "osc2.detune" to 12f,
                "osc1.position" to 0.3f, "osc2.position" to 0.5f, "osc2.level" to 0.6f, "osc1.level" to 0.6f,
                "filter.cutoff" to 4000f, "filter.reso" to 0.1f, "filter.envAmt" to 0.1f, "amp.attack" to 0.4f,
                "amp.sustain" to 0.9f, "amp.release" to 1f, "lfo.dest" to 1f, "lfo.rate" to 0.5f,
                "lfo.depth" to 0.35f, "reverb.mix" to 0.35f),
            corners = listOf(
                emptyMap(),
                mapOf("filter.cutoff" to 8000f, "osc1.position" to 0.6f),
                mapOf("filter.cutoff" to 1500f),
                mapOf("osc2.octave" to -1f, "filter.cutoff" to 2500f, "amp.attack" to 0.15f),
            ),
            routes = { listOf(r(VEL, it, "amp.attack", -0.3f), r(WHEEL, it, "lfo.depth", 0.5f),
                r(AT, it, "filter.cutoff", 0.3f)) },
        ),
        Def(
            "Wobble Bass",
            base = mapOf("osc1.table" to 5f, "osc1.position" to 0.3f, "osc1.octave" to -1f, "osc2.table" to 1f,
                "osc2.position" to 0.6f, "osc2.octave" to -1f, "osc2.level" to 0.4f, "filter.cutoff" to 300f,
                "filter.reso" to 0.55f, "filter.drive" to 0.6f, "filter.envAmt" to 0.2f, "amp.attack" to 0.003f,
                "amp.sustain" to 1f, "amp.release" to 0.12f, "lfo.dest" to 2f, "lfo.shape" to 1f, "lfo.rate" to 2f,
                "lfo.depth" to 0.45f, "voice.glide" to 0.04f, "reverb.mix" to 0.05f),
            corners = listOf(
                emptyMap(),
                mapOf("lfo.rate" to 4f),
                mapOf("lfo.rate" to 8f, "lfo.shape" to 4f),
                mapOf("lfo.rate" to 1f, "lfo.shape" to 3f, "filter.reso" to 0.7f),
            ),
            global = mapOf("voice.mode" to 1f),
            routes = { listOf(r(WHEEL, it, "lfo.rate", 0.3f), r(VEL, it, "filter.drive", 0.3f),
                r(AT, it, "lfo.depth", 0.3f)) },
        ),
        Def(
            "Space Drift",
            base = mapOf("osc1.table" to 2f, "osc1.position" to 0.4f, "osc2.table" to 5f, "osc2.position" to 0.2f,
                "osc2.octave" to 1f, "osc2.level" to 0.3f, "filter.cutoff" to 3000f, "filter.reso" to 0.2f,
                "amp.attack" to 1.5f, "amp.sustain" to 1f, "amp.release" to 4f, "lfo.dest" to 1f, "lfo.rate" to 0.15f,
                "lfo.depth" to 0.4f, "delay.mix" to 0.45f, "delay.feedback" to 0.6f, "delay.time" to 0.5f,
                "reverb.mix" to 0.6f, "reverb.size" to 0.95f),
            corners = listOf(
                emptyMap(),
                mapOf("osc1.table" to 3f, "osc1.position" to 0.7f),
                mapOf("osc1.table" to 4f, "osc1.position" to 0.2f, "filter.cutoff" to 1500f),
                mapOf("osc1.table" to 0f, "osc1.position" to 0.1f, "osc2.octave" to 2f, "filter.mode" to 1f),
            ),
            routes = { listOf(r(AT, it, "reverb.size", 0.3f), r(WHEEL, it, "lfo.depth", 0.6f),
                ModRoute(VEL, Matrix.MORPH_Y, 0.5f)) },
        ),
    )

    val names: List<String> = defs.map { it.name }

    fun build(name: String, reg: ParamRegistry): Patch? {
        val d = defs.firstOrNull { it.name == name } ?: return null
        fun values(overrides: Map<String, Float>) = FloatArray(reg.params.size) { reg.params[it].default }.also { v ->
            (d.base + overrides + d.global).forEach { (k, x) -> v[reg[k].id] = reg[k].clamp(x) }
        }
        val snapshots = d.corners.map(::values)
        return Patch(
            values = snapshots[0].copyOf(),
            snapshots = snapshots,
            slots = Factory.slots(reg),
            macroValues = List(Slots.TOTAL) { 0f },
            morphX = 0f,
            morphY = 0f,
            routes = d.routes(reg),
        )
    }
}
