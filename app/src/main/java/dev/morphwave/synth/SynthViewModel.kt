package dev.morphwave.synth

import android.app.Application
import android.content.Context
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import dev.morphwave.synth.data.Patch
import dev.morphwave.synth.data.PresetRepository
import dev.morphwave.synth.engine.EngineStats
import dev.morphwave.synth.engine.NativeEngine
import dev.morphwave.synth.engine.ParamInfo
import dev.morphwave.synth.engine.ParamRegistry
import dev.morphwave.synth.midi.LearnTarget
import dev.morphwave.synth.midi.MidiDeviceMonitor
import dev.morphwave.synth.midi.MidiLearn
import dev.morphwave.synth.model.Corners
import dev.morphwave.synth.model.Factory
import dev.morphwave.synth.model.FactoryPresets
import dev.morphwave.synth.model.Matrix
import dev.morphwave.synth.model.ModRoute
import dev.morphwave.synth.model.MacroAssign
import dev.morphwave.synth.model.MacroSlot
import dev.morphwave.synth.model.Slots
import dev.morphwave.synth.sensors.TiltController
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
    val modRoutes = mutableStateListOf<ModRoute>()

    // ---- MIDI
    val midi = MidiDeviceMonitor(app).also { it.start() }
    val learn = MidiLearn(app, registry)

    // ---- Presets
    private val presets = PresetRepository(app, registry)
    val presetNames = mutableStateListOf<String>()
    var currentPreset by mutableStateOf<String?>(null)
        private set
    /** Name of the loaded built-in preset (null when a user preset or edited sound is loaded). */
    var currentFactory by mutableStateOf<String?>(FactoryPresets.names.first())
        private set
    val factoryNames: List<String> = FactoryPresets.names

    // ---- Tilt
    private val prefs = app.getSharedPreferences("settings", Context.MODE_PRIVATE)
    private val tilt = TiltController(app, ::onTilt)
    val tiltAvailable get() = tilt.available
    var tiltEnabled by mutableStateOf(false)
        private set
    /** 0 = morph pad X/Y, 1..4 = macro knob M1..M4 (forward tilt raises it). */
    var tiltTarget by mutableIntStateOf(prefs.getInt("tiltTarget", 0))
        private set
    var tiltRangeDeg by mutableFloatStateOf(prefs.getFloat("tiltRange", 25f))
        private set
    private var tiltBaseX = 0f
    private var tiltBaseY = 0f
    private var tiltBaseMacro = 0f

    private val _stats = MutableStateFlow(EngineStats())
    val stats: StateFlow<EngineStats> = _stats.asStateFlow()
    private var pollJob: Job? = null

    init {
        val session = presets.loadSession()
        if (session != null) {
            applyPatch(session.first)
            currentPreset = session.second
            currentFactory = null
        } else {
            applyPatch(factoryPatch())
        }
        refreshPresetNames()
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

    // Must match isMorphable() in Params.h.
    private fun isMorphable(p: ParamInfo) =
        p.key != "master.volume" && p.key != "midi.bendRange" && p.key != "voice.mode" && p.key != "voice.velCurve"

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

    // ---------------------------------------------------------------- mod matrix

    fun setRoute(index: Int, route: ModRoute) {
        modRoutes[index] = route
        sendRoutes()
    }

    fun addRoute() {
        if (modRoutes.size >= Matrix.ROWS) return
        modRoutes.add(ModRoute(0, Matrix.MORPH_X, 0.3f))
        sendRoutes()
    }

    fun removeRoute(index: Int) {
        modRoutes.removeAt(index)
        sendRoutes()
    }

    private fun sendRoutes() {
        for (i in 0 until Matrix.ROWS) {
            val r = modRoutes.getOrNull(i)
            NativeEngine.nativeSetModRoute(i, r?.source ?: -1, r?.dest ?: -1, r?.amount ?: 0f)
        }
    }

    fun destLabel(dest: Int): String = when (dest) {
        Matrix.MORPH_X -> "Morph pad X"
        Matrix.MORPH_Y -> "Morph pad Y"
        else -> dev.morphwave.synth.ui.components.paramLabel(registry.params[dest])
    }

    // ---------------------------------------------------------------- MIDI learn

    fun learnLabel(t: LearnTarget): String = when (t) {
        is LearnTarget.Param -> dev.morphwave.synth.ui.components.paramLabel(registry.params[t.paramId])
        is LearnTarget.Macro -> "${Slots.label(t.slot)} ${macroSlots[t.slot].name}"
        LearnTarget.MorphX -> "Morph pad X"
        LearnTarget.MorphY -> "Morph pad Y"
    }

    /** Applies values that the engine changed from MIDI CCs, and MIDI-learn results. */
    private fun pollEngineUpdates() {
        val u = NativeEngine.nativePollUpdates()
        var morphMoved = false
        var i = 0
        while (i + 4 < u.size) {
            val kind = u[i].toInt()
            val id = u[i + 1].toInt()
            val v = u[i + 2]
            when (kind) {
                0 -> if (id in values.indices) values[id] = v
                1 -> if (id in macroValues.indices) macroValues[id] = v
                2 -> { morphX = v; morphMoved = true }
                3 -> { morphY = v; morphMoved = true }
                4 -> learn.onLearned(u[i + 3].toInt(), u[i + 4].toInt(), id)
            }
            i += 5
        }
        if (morphMoved) mirrorMorph()
    }

    // ---------------------------------------------------------------- tilt

    fun setTiltOn(on: Boolean) {
        tiltEnabled = on && tilt.available
        if (tiltEnabled) {
            tiltBaseX = morphX
            tiltBaseY = morphY
            tiltBaseMacro = if (tiltTarget > 0) macroValues[tiltTarget - 1] else 0f
            tilt.start()
        } else {
            tilt.stop()
        }
    }

    fun chooseTiltTarget(target: Int) {
        tiltTarget = target.coerceIn(0, 4)
        prefs.edit().putInt("tiltTarget", tiltTarget).apply()
        if (tiltEnabled) setTiltOn(true)  // recentre on the new target
    }

    fun chooseTiltRange(deg: Float) {
        tiltRangeDeg = deg.coerceIn(10f, 60f)
        prefs.edit().putFloat("tiltRange", tiltRangeDeg).apply()
    }

    private fun onTilt(roll: Float, pitch: Float) {
        if (!tiltEnabled) return
        val range = Math.toRadians(tiltRangeDeg.toDouble()).toFloat()
        if (tiltTarget == 0) {
            // Right edge down -> towards B/D, top edge away -> towards A/B (like a joystick).
            setMorph(tiltBaseX + roll / range * 0.5f, tiltBaseY - pitch / range * 0.5f)
        } else {
            setMacro(tiltTarget - 1, tiltBaseMacro + pitch / range)
        }
    }

    // ---------------------------------------------------------------- presets

    fun refreshPresetNames() {
        presetNames.clear()
        presetNames.addAll(presets.list())
    }

    fun presetExists(name: String) = presets.exists(name)

    fun savePreset(name: String): Boolean {
        val clean = presets.sanitize(name)
        if (clean.isEmpty()) return false
        presets.save(clean, currentPatch())
        currentPreset = clean
        currentFactory = null
        refreshPresetNames()
        return true
    }

    fun loadPreset(name: String) {
        val p = presets.load(name) ?: return
        applyPatch(p)
        currentPreset = name
        currentFactory = null
    }

    fun loadFactory(name: String) {
        applyPatch(FactoryPresets.build(name, registry) ?: return)
        currentPreset = null
        currentFactory = name
    }

    fun deletePreset(name: String) {
        presets.delete(name)
        if (currentPreset == name) currentPreset = null
        refreshPresetNames()
    }

    private fun factoryPatch(): Patch = FactoryPresets.build(FactoryPresets.names.first(), registry)!!


    private fun currentPatch() = Patch(
        values = FloatArray(values.size) { values[it] },
        snapshots = snapshots.map { it.copyOf() },
        slots = macroSlots.toList(),
        macroValues = macroValues.toList(),
        morphX = morphX,
        morphY = morphY,
        routes = modRoutes.toList(),
    )

    private fun applyPatch(p: Patch) {
        NativeEngine.nativeAllNotesOff()
        p.snapshots.forEachIndexed { i, s ->
            snapshots[i] = s.copyOf()
            NativeEngine.nativeSetSnapshot(i, s)
        }
        macroSlots.clear()
        val slots = p.slots.ifEmpty { Factory.slots(registry) }
        macroSlots.addAll(List(Slots.TOTAL) { i -> slots.getOrElse(i) { MacroSlot(Slots.label(i), emptyList()) } })
        macroSlots.indices.forEach(::sendSlot)
        for (i in 0 until Slots.TOTAL) {
            macroValues[i] = -1f  // force resend
            setMacro(i, if (i < Slots.MACROS) p.macroValues.getOrElse(i) { 0f } else 0f)
        }
        modRoutes.clear()
        modRoutes.addAll((p.routes ?: Factory.routes(registry)).take(Matrix.ROWS))
        sendRoutes()
        setMorph(p.morphX, p.morphY)
        // Saved values that differ from the blend are knob edits made after the last pad move.
        // Only those are sent, so stepped params that equal the blend keep morphing smoothly.
        registry.params.forEach { info -> setParam(info, p.values[info.id]) }
    }

    // ---------------------------------------------------------------- audio lifecycle

    fun startAudio() {
        NativeEngine.nativeStart()
        if (tiltEnabled) tilt.start()
        pollJob?.cancel()
        pollJob = viewModelScope.launch {
            var tick = 0
            while (isActive) {
                pollEngineUpdates()
                if (tick++ % 8 == 0) _stats.value = EngineStats.from(NativeEngine.nativeGetStats())
                delay(33)
            }
        }
    }

    fun stopAudio() {
        pollJob?.cancel()
        tilt.stop()
        if (learn.learning != null) learn.cancel()
        NativeEngine.nativeAllNotesOff()
        // Release any hold buttons that were down when the app went to the background.
        for (h in 0 until Slots.HOLDS) setHold(h, false)
        presets.saveSession(currentPatch(), currentPreset)
        NativeEngine.nativeStop()
        _stats.value = EngineStats.from(NativeEngine.nativeGetStats())
    }

    override fun onCleared() {
        tilt.stop()
        midi.stop()
        super.onCleared()
    }
}
