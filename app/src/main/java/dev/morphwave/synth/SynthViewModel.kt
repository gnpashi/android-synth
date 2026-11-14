package dev.morphwave.synth

import android.app.Application
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import dev.morphwave.synth.engine.EngineStats
import dev.morphwave.synth.engine.NativeEngine
import dev.morphwave.synth.engine.ParamInfo
import dev.morphwave.synth.engine.ParamRegistry
import dev.morphwave.synth.midi.MidiDeviceMonitor
import dev.morphwave.synth.model.Corners
import dev.morphwave.synth.model.Factory
import dev.morphwave.synth.model.MacroAssign
import dev.morphwave.synth.model.MacroSlot
import dev.morphwave.synth.model.Slots
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch

class SynthViewModel(app: Application) : AndroidViewModel(app) {

    init {
        NativeEngine.nativeCreate()
    }

    val registry: ParamRegistry = ParamRegistry.load()
    val wavetableNames: List<String> = NativeEngine.nativeGetWavetableNames().toList()

    /** UI-side copy of every parameter's base value (before macros), indexed by param id. */
    val values = mutableStateListOf<Float>().apply { addAll(registry.params.map { it.default }) }

    // ---- Perform state
    private val snapshots: MutableList<FloatArray> = Factory.snapshots(registry).toMutableList()
    var morphX by mutableFloatStateOf(0f)
        private set
    var morphY by mutableFloatStateOf(0f)
        private set
    val macroValues = mutableStateListOf<Float>().apply { repeat(Slots.TOTAL) { add(0f) } }
    val macroSlots = mutableStateListOf<MacroSlot>().apply { addAll(Factory.slots(registry)) }

    val midi = MidiDeviceMonitor(app).also { it.start() }

    private val _stats = MutableStateFlow(EngineStats())
    val stats: StateFlow<EngineStats> = _stats.asStateFlow()
    private var statsJob: Job? = null

    init {
        snapshots.forEachIndexed { i, s -> NativeEngine.nativeSetSnapshot(i, s) }
        macroSlots.indices.forEach(::sendSlot)
        setMorph(0f, 0f)  // start on corner A
    }

    fun param(key: String): ParamInfo = registry[key]
    fun value(info: ParamInfo): Float = values[info.id]

    /** Main thread only. */
    fun setParam(info: ParamInfo, value: Float) {
        val v = info.clamp(value)
        if (values[info.id] == v) return
        values[info.id] = v
        NativeEngine.nativeSetParam(info.id, v)
    }

    fun noteOn(note: Int, velocity: Int = 100) = NativeEngine.nativeNoteOn(note, velocity)
    fun noteOff(note: Int) = NativeEngine.nativeNoteOff(note)

    // ---------------------------------------------------------------- morph pad

    /** Moves the morph point; the engine blends all morphable parameters from the 4 corners. */
    fun setMorph(x: Float, y: Float) {
        morphX = x.coerceIn(0f, 1f)
        morphY = y.coerceIn(0f, 1f)
        NativeEngine.nativeSetMorph(morphX, morphY)
        mirrorMorph()
    }

    fun recallCorner(corner: Int) {
        val (x, y) = Corners.positions[corner]
        setMorph(x, y)
    }

    /** Saves the current sound (all base values) into a corner. */
    fun storeCorner(corner: Int) {
        val s = FloatArray(values.size) { values[it] }
        snapshots[corner] = s
        NativeEngine.nativeSetSnapshot(corner, s)
    }

    /** Same blend as SynthCore::applyMorph, so the edit pages show what the engine plays. */
    private fun mirrorMorph() {
        val x = morphX
        val y = morphY
        val w = floatArrayOf((1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y)
        val nearest = w.indices.maxBy { w[it] }
        for (p in registry.params) {
            if (!isMorphable(p)) continue
            values[p.id] = if (p.stepped) {
                snapshots[nearest][p.id]
            } else {
                var n = 0f
                for (c in 0 until 4) n += w[c] * p.toNormalized(snapshots[c][p.id])
                p.fromNormalized(n)
            }
        }
    }

    private fun isMorphable(p: ParamInfo) = p.key != "master.volume" && p.key != "midi.bendRange"

    // ---------------------------------------------------------------- macros & holds

    fun setMacro(slot: Int, value: Float) {
        val v = value.coerceIn(0f, 1f)
        if (macroValues[slot] == v) return
        macroValues[slot] = v
        NativeEngine.nativeSetMacro(slot, v)
    }

    fun setHold(hold: Int, pressed: Boolean) = setMacro(Slots.MACROS + hold, if (pressed) 1f else 0f)

    fun setAssign(slot: Int, index: Int, assign: MacroAssign) {
        val s = macroSlots[slot]
        macroSlots[slot] = s.copy(assigns = s.assigns.toMutableList().also { it[index] = assign })
        sendSlot(slot)
    }

    fun addAssign(slot: Int) {
        val s = macroSlots[slot]
        if (s.assigns.size >= Slots.MAX_ASSIGNS) return
        macroSlots[slot] = s.copy(assigns = s.assigns + MacroAssign(registry["filter.cutoff"].id, 0.3f))
        sendSlot(slot)
    }

    fun removeAssign(slot: Int, index: Int) {
        val s = macroSlots[slot]
        macroSlots[slot] = s.copy(assigns = s.assigns.toMutableList().also { it.removeAt(index) })
        sendSlot(slot)
    }

    fun renameSlot(slot: Int, name: String) {
        macroSlots[slot] = macroSlots[slot].copy(name = name.take(10))
    }

    private fun sendSlot(slot: Int) {
        val assigns = macroSlots[slot].assigns
        for (i in 0 until Slots.MAX_ASSIGNS) {
            val a = assigns.getOrNull(i)
            NativeEngine.nativeSetMacroAssign(slot, i, a?.paramId ?: -1, a?.amount ?: 0f)
        }
    }

    // ---------------------------------------------------------------- audio lifecycle

    fun startAudio() {
        NativeEngine.nativeStart()
        statsJob?.cancel()
        statsJob = viewModelScope.launch {
            while (isActive) {
                _stats.value = EngineStats.from(NativeEngine.nativeGetStats())
                delay(250)
            }
        }
    }

    fun stopAudio() {
        statsJob?.cancel()
        NativeEngine.nativeAllNotesOff()
        // Release any hold buttons that were down when the app went to the background.
        for (h in 0 until Slots.HOLDS) setHold(h, false)
        NativeEngine.nativeStop()
        _stats.value = EngineStats.from(NativeEngine.nativeGetStats())
    }

    override fun onCleared() {
        midi.stop()
        super.onCleared()
    }
}
