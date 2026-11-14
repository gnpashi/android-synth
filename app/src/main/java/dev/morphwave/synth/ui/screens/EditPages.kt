package dev.morphwave.synth.ui.screens

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.width
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.unit.sp
import dev.morphwave.synth.ui.SynthColors
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import dev.morphwave.synth.SynthViewModel
import androidx.compose.foundation.layout.fillMaxHeight
import dev.morphwave.synth.ui.components.MacroEditor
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

private val LFO_SHAPES = listOf("Sine", "Tri", "Saw", "Square", "S&H")
private val LFO_TARGETS = listOf("Pitch", "Position", "Cutoff", "Amp")

@Composable
private fun OscSection(vm: SynthViewModel, n: Int, size: Dp) {
    Section("Oscillator $n") {
        K(vm, "osc$n.table", size, format = { vm.wavetableNames.getOrElse(it.toInt()) { "?" } })
        K(vm, "osc$n.position", size)
        K(vm, "osc$n.octave", size)
        K(vm, "osc$n.detune", size)
        K(vm, "osc$n.level", size)
    }
}

@Composable
fun OscillatorPage(vm: SynthViewModel) {
    BoxWithConstraints(Modifier.fillMaxSize()) {
        val size = knobSizeFor(maxWidth, maxHeight, rows = 2, maxPerRow = 7, sectionsPerRow = 2)
        Column(
            Modifier.fillMaxSize(),
            verticalArrangement = Arrangement.spacedBy(8.dp, Alignment.CenterVertically),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                OscSection(vm, 1, size)
                Section("Master") {
                    K(vm, "midi.bendRange", size)
                    K(vm, "master.volume", size)
                }
            }
            Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                OscSection(vm, 2, size)
                // Keeps the two oscillator sections left-aligned with each other.
                Spacer(Modifier.width((size + 10.dp) * 2 + 16.dp))
            }
        }
    }
}

@Composable
fun ModulationPage(vm: SynthViewModel) {
    BoxWithConstraints(Modifier.fillMaxSize()) {
        val size = knobSizeFor(maxWidth * 0.3f, maxHeight - 20.dp, rows = 2, maxPerRow = 2, sectionsPerRow = 1)
        Row(Modifier.fillMaxSize(), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Column(
                Modifier.fillMaxHeight(),
                verticalArrangement = Arrangement.spacedBy(6.dp, Alignment.CenterVertically),
                horizontalAlignment = Alignment.CenterHorizontally,
            ) {
                Section("LFO") {
                    Column {
                        Row {
                            K(vm, "lfo.rate", size,
                                format = { if (it < 10f) "%.2f Hz".format(it) else "%.1f Hz".format(it) })
                            K(vm, "lfo.shape", size, format = { LFO_SHAPES.getOrElse(it.toInt()) { "?" } })
                        }
                        Row {
                            K(vm, "lfo.dest", size, format = { LFO_TARGETS.getOrElse(it.toInt()) { "?" } })
                            K(vm, "lfo.depth", size)
                        }
                    }
                }
            }
            MacroEditor(vm, Modifier.weight(1f).fillMaxHeight())
        }
    }
}

@Composable
fun EffectsPage(vm: SynthViewModel) {
    BoxWithConstraints(Modifier.fillMaxSize()) {
        val size = knobSizeFor(maxWidth, maxHeight, rows = 1, maxPerRow = 6, sectionsPerRow = 2)
        Row(
            Modifier.fillMaxSize(),
            horizontalArrangement = Arrangement.spacedBy(12.dp, Alignment.CenterHorizontally),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Section("Delay") {
                K(vm, "delay.time", size)
                K(vm, "delay.feedback", size)
                K(vm, "delay.mix", size)
            }
            Section("Reverb") {
                K(vm, "reverb.size", size)
                K(vm, "reverb.damp", size)
                K(vm, "reverb.mix", size)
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
