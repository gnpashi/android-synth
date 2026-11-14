package dev.morphwave.synth.ui.screens

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import dev.morphwave.synth.SynthViewModel
import dev.morphwave.synth.ui.components.ParamKnob
import dev.morphwave.synth.ui.components.Section
import dev.morphwave.synth.ui.components.knobSizeFor

private val FILTER_MODES = listOf("LP", "BP", "HP")

/** Knob bound to a parameter key, sized for the current page. */
@Composable
private fun K(
    vm: SynthViewModel,
    key: String,
    size: Dp,
    label: String? = null,
    format: ((Float) -> String)? = null,
) {
    val info = vm.param(key)
    if (format != null) {
        ParamKnob(info, vm.value(info), { vm.setParam(info, it) }, size = size,
            label = label ?: info.name, format = format)
    } else {
        ParamKnob(info, vm.value(info), { vm.setParam(info, it) }, size = size, label = label ?: info.name)
    }
}

@Composable
fun OscillatorPage(vm: SynthViewModel) {
    BoxWithConstraints(Modifier.fillMaxSize()) {
        val size = knobSizeFor(maxWidth, maxHeight, rows = 1, maxPerRow = 7, sectionsPerRow = 2)
        Row(
            Modifier.fillMaxSize(),
            horizontalArrangement = Arrangement.spacedBy(12.dp, Alignment.CenterHorizontally),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Section("Oscillator 1") {
                K(vm, "osc1.table", size, format = { vm.wavetableNames.getOrElse(it.toInt()) { "?" } })
                K(vm, "osc1.position", size)
                K(vm, "osc1.octave", size)
                K(vm, "osc1.detune", size)
                K(vm, "osc1.level", size)
            }
            Section("Master") {
                K(vm, "midi.bendRange", size)
                K(vm, "master.volume", size)
            }
        }
    }
}

@Composable
fun FilterEnvPage(vm: SynthViewModel) {
    BoxWithConstraints(Modifier.fillMaxSize()) {
        val size = knobSizeFor(maxWidth, maxHeight, rows = 2, maxPerRow = 9, sectionsPerRow = 2)
        Column(
            Modifier.fillMaxSize(),
            verticalArrangement = Arrangement.spacedBy(8.dp, Alignment.CenterVertically),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.Center) {
                Section("Filter") {
                    K(vm, "filter.mode", size, format = { FILTER_MODES.getOrElse(it.toInt()) { "?" } })
                    K(vm, "filter.cutoff", size)
                    K(vm, "filter.reso", size)
                    K(vm, "filter.drive", size)
                    K(vm, "filter.envAmt", size)
                    K(vm, "filter.keyTrack", size)
                    K(vm, "filter.velocity", size)
                }
            }
            Row(
                Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(12.dp, Alignment.CenterHorizontally),
            ) {
                Section("Amp envelope") {
                    K(vm, "amp.attack", size)
                    K(vm, "amp.decay", size)
                    K(vm, "amp.sustain", size)
                    K(vm, "amp.release", size)
                    K(vm, "amp.velocity", size)
                }
                Section("Filter envelope") {
                    K(vm, "fenv.attack", size)
                    K(vm, "fenv.decay", size)
                    K(vm, "fenv.sustain", size)
                    K(vm, "fenv.release", size)
                }
            }
        }
    }
}
