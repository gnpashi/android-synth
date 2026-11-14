package dev.morphwave.synth.data

import android.content.Context
import android.util.Log
import dev.morphwave.synth.engine.ParamRegistry
import dev.morphwave.synth.model.MacroAssign
import dev.morphwave.synth.model.MacroSlot
import dev.morphwave.synth.model.Matrix
import dev.morphwave.synth.model.ModRoute
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

/** A complete patch: current sound, the 4 morph corners, macros/holds and pad position. */
data class Patch(
    val values: FloatArray,             // base value per param id
    val snapshots: List<FloatArray>,    // 4 corners, per param id
    val slots: List<MacroSlot>,         // 4 macros + 4 holds
    val macroValues: List<Float>,       // knob positions (holds are saved released)
    val morphX: Float,
    val morphY: Float,
    val routes: List<ModRoute>?,       // mod matrix; null = not in file (use defaults)
)

/**
 * Presets are JSON files in app storage (files/presets/<name>.json). Parameters are stored by
 * key, so presets keep loading after parameters are added; unknown keys are ignored and missing
 * ones fall back to defaults.
 */
class PresetRepository(context: Context, private val registry: ParamRegistry) {

    private val dir = File(context.filesDir, "presets").apply { mkdirs() }
    private val sessionFile = File(context.filesDir, "session.json")

    fun list(): List<String> =
        dir.listFiles { f -> f.extension == "json" }?.map { it.nameWithoutExtension }?.sortedBy { it.lowercase() }
            ?: emptyList()

    fun save(name: String, patch: Patch) = write(fileFor(name), patch, name)
    fun load(name: String): Patch? = read(fileFor(name))
    fun delete(name: String) = fileFor(name).delete()
    fun exists(name: String) = fileFor(name).exists()

    fun saveSession(patch: Patch, presetName: String?) = write(sessionFile, patch, presetName ?: "")
    fun loadSession(): Pair<Patch, String?>? {
        val patch = read(sessionFile) ?: return null
        val name = runCatching { JSONObject(sessionFile.readText()).optString("name") }.getOrNull()
        return patch to name?.ifBlank { null }
    }

    /** Keeps names safe as file names. */
    fun sanitize(name: String): String = name.trim().replace(Regex("[^\\p{L}\\p{N} _\\-+#]"), "").take(40)

    private fun fileFor(name: String) = File(dir, sanitize(name) + ".json")

    // ---------------------------------------------------------------- JSON

    private fun valuesToJson(v: FloatArray) = JSONObject().apply {
        registry.params.forEach { p -> put(p.key, v[p.id].toDouble()) }
    }

    private fun valuesFromJson(o: JSONObject?): FloatArray = FloatArray(registry.params.size) { id ->
        val p = registry.params[id]
        if (o != null && o.has(p.key)) p.clamp(o.getDouble(p.key).toFloat()) else p.default
    }

    private fun write(file: File, patch: Patch, name: String) {
        val json = JSONObject()
            .put("format", "morphwave-patch")
            .put("version", 1)
            .put("name", name)
            .put("values", valuesToJson(patch.values))
            .put("snapshots", JSONArray().apply { patch.snapshots.forEach { put(valuesToJson(it)) } })
            .put("macros", JSONArray().apply {
                patch.slots.forEachIndexed { i, s ->
                    put(JSONObject()
                        .put("name", s.name)
                        .put("value", patch.macroValues.getOrElse(i) { 0f }.toDouble())
                        .put("assigns", JSONArray().apply {
                            s.assigns.forEach { a ->
                                put(JSONObject().put("param", registry.params[a.paramId].key).put("amount", a.amount.toDouble()))
                            }
                        }))
                }
            })
            .put("morph", JSONObject().put("x", patch.morphX.toDouble()).put("y", patch.morphY.toDouble()))
            .put("modMatrix", JSONArray().apply {
                patch.routes.orEmpty().forEach { r ->
                    put(JSONObject()
                        .put("source", Matrix.sourceKeys[r.source])
                        .put("dest", destKey(r.dest))
                        .put("amount", r.amount.toDouble()))
                }
            })
        runCatching { file.writeText(json.toString(2)) }.onFailure { Log.e(TAG, "Saving ${file.name} failed", it) }
    }

    private fun read(file: File): Patch? {
        if (!file.exists()) return null
        return runCatching {
            val o = JSONObject(file.readText())
            val snaps = o.optJSONArray("snapshots")
            val macros = o.optJSONArray("macros")
            val morph = o.optJSONObject("morph")
            val slots = mutableListOf<MacroSlot>()
            val macroValues = mutableListOf<Float>()
            for (i in 0 until (macros?.length() ?: 0)) {
                val m = macros!!.getJSONObject(i)
                val assigns = mutableListOf<MacroAssign>()
                val arr = m.optJSONArray("assigns")
                for (k in 0 until (arr?.length() ?: 0)) {
                    val a = arr!!.getJSONObject(k)
                    val p = runCatching { registry[a.getString("param")] }.getOrNull() ?: continue
                    assigns += MacroAssign(p.id, a.getDouble("amount").toFloat().coerceIn(-1f, 1f))
                }
                slots += MacroSlot(m.optString("name", "Macro ${i + 1}"), assigns)
                macroValues += if (i < 4) m.optDouble("value", 0.0).toFloat() else 0f
            }
            Patch(
                values = valuesFromJson(o.optJSONObject("values")),
                snapshots = List(4) { valuesFromJson(snaps?.optJSONObject(it)) },
                slots = slots,
                macroValues = macroValues,
                morphX = morph?.optDouble("x", 0.0)?.toFloat() ?: 0f,
                morphY = morph?.optDouble("y", 0.0)?.toFloat() ?: 0f,
                routes = o.optJSONArray("modMatrix")?.let { arr ->
                    (0 until arr.length()).mapNotNull { k ->
                        val r = arr.getJSONObject(k)
                        val src = Matrix.sourceKeys.indexOf(r.optString("source"))
                        val dest = destFromKey(r.optString("dest"))
                        if (src < 0 || dest == null) null
                        else ModRoute(src, dest, r.optDouble("amount", 0.0).toFloat().coerceIn(-1f, 1f))
                    }
                },
            )
        }.onFailure { Log.e(TAG, "Loading ${file.name} failed", it) }.getOrNull()
    }

    private fun destKey(dest: Int) = when (dest) {
        Matrix.MORPH_X -> "morphX"
        Matrix.MORPH_Y -> "morphY"
        else -> "param:" + registry.params[dest].key
    }

    private fun destFromKey(s: String): Int? = when {
        s == "morphX" -> Matrix.MORPH_X
        s == "morphY" -> Matrix.MORPH_Y
        s.startsWith("param:") -> runCatching { registry[s.removePrefix("param:")].id }.getOrNull()
        else -> null
    }

    private companion object {
        const val TAG = "MorphwavePresets"
    }
}
