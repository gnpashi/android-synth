package dev.morphwave.synth.midi

import android.content.Context
import android.util.Log
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.runtime.staticCompositionLocalOf
import dev.morphwave.synth.engine.NativeEngine
import dev.morphwave.synth.engine.ParamRegistry
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

/** Something a MIDI CC can be mapped to. type/id match CcTargetType in Event.h. */
sealed interface LearnTarget {
    val type: Int
    val id: Int

    data class Param(val paramId: Int) : LearnTarget {
        override val type = 0
        override val id = paramId
    }

    data class Macro(val slot: Int) : LearnTarget {
        override val type = 1
        override val id = slot
    }

    data object MorphX : LearnTarget {
        override val type = 2
        override val id = 0
    }

    data object MorphY : LearnTarget {
        override val type = 3
        override val id = 0
    }

    companion object {
        fun from(type: Int, id: Int): LearnTarget? = when (type) {
            0 -> Param(id)
            1 -> Macro(id)
            2 -> MorphX
            3 -> MorphY
            else -> null
        }
    }
}

/**
 * MIDI Learn: long-press a control, move a knob on the keyboard, done.
 * The mapping itself lives in the native engine (so CCs never touch the JVM on the way to the
 * sound); this class mirrors it for the UI and persists it to midi_mappings.json.
 */
class MidiLearn(context: Context, private val registry: ParamRegistry) {

    private val file = File(context.filesDir, "midi_mappings.json")

    /** Target currently waiting for a CC, or null. */
    var learning by mutableStateOf<LearnTarget?>(null)
        private set

    /** CC number -> target. */
    val mappings = mutableStateMapOf<Int, LearnTarget>()

    init {
        load()
    }

    fun ccFor(target: LearnTarget): Int? = mappings.entries.firstOrNull { it.value == target }?.key

    fun start(target: LearnTarget) {
        learning = target
        NativeEngine.nativeSetLearn(target.type, target.id)
    }

    fun cancel() {
        learning = null
        NativeEngine.nativeSetLearn(-1, 0)
    }

    fun clear(target: LearnTarget) {
        mappings.entries.filter { it.value == target }.map { it.key }.forEach { cc ->
            mappings.remove(cc)
            NativeEngine.nativeSetCcMap(cc, -1, 0)
        }
        save()
    }

    /** Called when the engine reports that a CC was learned. */
    fun onLearned(cc: Int, type: Int, id: Int) {
        val target = LearnTarget.from(type, id) ?: return
        mappings.entries.filter { it.value == target }.map { it.key }.forEach { mappings.remove(it) }
        mappings[cc] = target
        learning = null
        save()
    }

    // ---------------------------------------------------------------- persistence
    // Params are stored by key (not id) so mappings survive parameter-table changes.

    private fun encode(t: LearnTarget): String = when (t) {
        is LearnTarget.Param -> "param:" + registry.params[t.paramId].key
        is LearnTarget.Macro -> "macro:${t.slot}"
        LearnTarget.MorphX -> "morphX"
        LearnTarget.MorphY -> "morphY"
    }

    private fun decode(s: String): LearnTarget? = when {
        s.startsWith("param:") -> runCatching { LearnTarget.Param(registry[s.removePrefix("param:")].id) }.getOrNull()
        s.startsWith("macro:") -> s.removePrefix("macro:").toIntOrNull()?.let { LearnTarget.Macro(it) }
        s == "morphX" -> LearnTarget.MorphX
        s == "morphY" -> LearnTarget.MorphY
        else -> null
    }

    private fun save() {
        val arr = JSONArray()
        mappings.forEach { (cc, t) -> arr.put(JSONObject().put("cc", cc).put("target", encode(t))) }
        runCatching { file.writeText(JSONObject().put("mappings", arr).toString(2)) }
            .onFailure { Log.e(TAG, "Saving MIDI mappings failed", it) }
    }

    private fun load() {
        if (!file.exists()) return
        runCatching {
            val arr = JSONObject(file.readText()).getJSONArray("mappings")
            for (i in 0 until arr.length()) {
                val o = arr.getJSONObject(i)
                val target = decode(o.getString("target")) ?: continue
                val cc = o.getInt("cc")
                mappings[cc] = target
                NativeEngine.nativeSetCcMap(cc, target.type, target.id)
            }
        }.onFailure { Log.e(TAG, "Loading MIDI mappings failed", it) }
    }

    private companion object {
        const val TAG = "MorphwaveLearn"
    }
}

/** Gives every knob access to MIDI Learn without threading it through each call. */
val LocalMidiLearn = staticCompositionLocalOf<MidiLearn?> { null }
