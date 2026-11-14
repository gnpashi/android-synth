package dev.morphwave.synth

import android.app.Application
import androidx.compose.runtime.mutableStateListOf
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import dev.morphwave.synth.engine.EngineStats
import dev.morphwave.synth.engine.NativeEngine
import dev.morphwave.synth.engine.ParamInfo
import dev.morphwave.synth.engine.ParamRegistry
import dev.morphwave.synth.midi.MidiDeviceMonitor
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

    /** UI-side copy of every parameter value, indexed by param id. */
    val values = mutableStateListOf<Float>().apply { addAll(registry.params.map { it.default }) }

    val midi = MidiDeviceMonitor(app).also { it.start() }

    private val _stats = MutableStateFlow(EngineStats())
    val stats: StateFlow<EngineStats> = _stats.asStateFlow()
    private var statsJob: Job? = null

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
        NativeEngine.nativeStop()
        _stats.value = EngineStats.from(NativeEngine.nativeGetStats())
    }

    override fun onCleared() {
        midi.stop()
        super.onCleared()
    }
}
