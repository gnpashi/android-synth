package dev.morphwave.synth.engine

data class ParamInfo(
    val id: Int,
    val key: String,
    val name: String,
    val min: Float,
    val max: Float,
    val default: Float,
    val stepped: Boolean,
) {
    fun clamp(v: Float): Float {
        val c = v.coerceIn(min, max)
        return if (stepped) Math.round(c).toFloat() else c
    }

    fun toNormalized(v: Float): Float = if (max > min) (v - min) / (max - min) else 0f
    fun fromNormalized(n: Float): Float = clamp(min + n.coerceIn(0f, 1f) * (max - min))
}

/** Parameter table read once from the native engine (single source of truth: ParamDefs.inc). */
class ParamRegistry private constructor(val params: List<ParamInfo>) {
    private val byKey = params.associateBy { it.key }

    operator fun get(key: String): ParamInfo =
        byKey[key] ?: error("Unknown parameter key '$key' (is ParamDefs.inc in sync?)")

    companion object {
        fun load(): ParamRegistry {
            val params = NativeEngine.nativeGetParamTable()
                .lineSequence()
                .filter { it.isNotBlank() }
                .map { line ->
                    val f = line.split('\t')
                    ParamInfo(
                        id = f[0].toInt(),
                        key = f[1],
                        name = f[2],
                        min = f[3].toFloat(),
                        max = f[4].toFloat(),
                        default = f[5].toFloat(),
                        stepped = f[6] == "1",
                    )
                }
                .toList()
            return ParamRegistry(params)
        }
    }
}
