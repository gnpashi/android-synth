package dev.morphwave.synth.ui.screens

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import dev.morphwave.synth.SynthViewModel
import dev.morphwave.synth.engine.EngineStats
import dev.morphwave.synth.midi.MidiStatus
import dev.morphwave.synth.ui.SynthColors
import dev.morphwave.synth.ui.components.ParamKnob
import dev.morphwave.synth.ui.components.PianoStrip

/** Stage 1 screen: connection/latency status, oscillator knobs and a test keyboard. */
@Composable
fun TestScreen(vm: SynthViewModel) {
    val midi by vm.midi.status.collectAsStateWithLifecycle()
    val stats by vm.stats.collectAsStateWithLifecycle()

    Column(
        Modifier
            .fillMaxSize()
            .background(SynthColors.Background)
            .padding(horizontal = 24.dp, vertical = 12.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        StatusBar(midi, stats, onMidiTap = { vm.midi.rescan() })

        Row(
            Modifier
                .fillMaxWidth()
                .weight(1f),
            horizontalArrangement = Arrangement.SpaceEvenly,
            verticalAlignment = Alignment.CenterVertically,
        ) {
            val table = vm.param("osc1.table")
            ParamKnob(table, vm.value(table), { vm.setParam(table, it) },
                format = { vm.wavetableNames.getOrElse(it.toInt()) { "?" } })
            val pos = vm.param("osc1.position")
            ParamKnob(pos, vm.value(pos), { vm.setParam(pos, it) })
            val oct = vm.param("osc1.octave")
            ParamKnob(oct, vm.value(oct), { vm.setParam(oct, it) })
            val det = vm.param("osc1.detune")
            ParamKnob(det, vm.value(det), { vm.setParam(det, it) }, format = { "%+.0f ct".format(it) })
            val lvl = vm.param("osc1.level")
            ParamKnob(lvl, vm.value(lvl), { vm.setParam(lvl, it) })
            val bend = vm.param("midi.bendRange")
            ParamKnob(bend, vm.value(bend), { vm.setParam(bend, it) }, format = { "±${it.toInt()}" })
            val vol = vm.param("master.volume")
            ParamKnob(vol, vm.value(vol), { vm.setParam(vol, it) })
        }

        PianoStrip(
            firstNote = 48,
            octaves = 2,
            onNoteOn = { vm.noteOn(it) },
            onNoteOff = { vm.noteOff(it) },
            modifier = Modifier
                .fillMaxWidth()
                .height(120.dp),
        )
    }
}

@Composable
private fun StatusBar(midi: MidiStatus, stats: EngineStats, onMidiTap: () -> Unit) {
    Row(
        Modifier.fillMaxWidth(),
        horizontalArrangement = Arrangement.spacedBy(12.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        val (dot, text) = when (midi) {
            MidiStatus.Unavailable -> SynthColors.Bad to "MIDI not supported on this device"
            MidiStatus.NoDevice -> SynthColors.TextDim to "No MIDI keyboard — plug in via USB-OTG"
            is MidiStatus.Connecting -> SynthColors.Warn to "Connecting ${midi.name}…"
            is MidiStatus.Connected -> SynthColors.Ok to midi.name + if (midi.usb) " (USB)" else ""
            is MidiStatus.Failed -> SynthColors.Bad to "${midi.name}: ${midi.reason} — tap to retry"
        }
        Chip(Modifier.clickable(onClick = onMidiTap)) {
            Box(Modifier.size(12.dp).background(dot, CircleShape))
            Text(text, color = SynthColors.Text, fontSize = 15.sp, fontWeight = FontWeight.Medium)
        }
        if (midi is MidiStatus.Connected) {
            Chip {
                Text("events ${stats.midiEvents}", color = SynthColors.TextDim, fontSize = 13.sp)
                Text(noteName(stats.activeNote), color = SynthColors.Accent, fontSize = 15.sp,
                    fontWeight = FontWeight.SemiBold)
            }
        }
        Spacer(Modifier.weight(1f))
        Chip {
            if (!stats.running) {
                Text("audio stopped", color = SynthColors.Bad, fontSize = 13.sp)
            } else {
                val path = (if (stats.aaudio) "AAudio" else "OpenSL") + " · " +
                    (if (stats.exclusive) "exclusive" else "shared")
                Text(path, color = if (stats.exclusive) SynthColors.Ok else SynthColors.Warn, fontSize = 13.sp)
                Text(
                    "${stats.sampleRate / 1000f} kHz · burst ${stats.framesPerBurst} · " +
                        "buf ${stats.bufferSize} (%.1f ms)".format(stats.bufferMs) +
                        (if (stats.latencyMs >= 0) " · out %.1f ms".format(stats.latencyMs) else "") +
                        " · xruns ${stats.xruns} · cpu %.0f%%".format(stats.cpuLoad * 100f),
                    color = SynthColors.TextDim,
                    fontSize = 13.sp,
                )
            }
        }
    }
}

@Composable
private fun Chip(modifier: Modifier = Modifier, content: @Composable () -> Unit) {
    Row(
        modifier
            .background(SynthColors.Surface, RoundedCornerShape(10.dp))
            .padding(horizontal = 14.dp, vertical = 10.dp),
        horizontalArrangement = Arrangement.spacedBy(10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) { content() }
}

private val NOTE_NAMES = arrayOf("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B")

private fun noteName(note: Int): String =
    if (note < 0) "—" else NOTE_NAMES[note % 12] + (note / 12 - 1)
