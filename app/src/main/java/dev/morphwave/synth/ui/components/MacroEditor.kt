package dev.morphwave.synth.ui.components

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import dev.morphwave.synth.SynthViewModel
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.ui.input.pointer.pointerInput
import dev.morphwave.synth.engine.ParamInfo
import dev.morphwave.synth.midi.LearnTarget
import dev.morphwave.synth.model.MacroAssign
import dev.morphwave.synth.model.Slots
import dev.morphwave.synth.ui.SynthColors

/** Edits what each macro knob (M1-M4) and hold button (H1-H4) controls, and by how much. */
@Composable
fun MacroEditor(vm: SynthViewModel, modifier: Modifier = Modifier) {
    var slot by remember { mutableIntStateOf(0) }
    val current = vm.macroSlots[slot]

    Column(
        modifier
            .background(SynthColors.Surface, RoundedCornerShape(12.dp))
            .padding(10.dp),
        verticalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        Row(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalAlignment = Alignment.CenterVertically) {
            Text("MACROS & HOLDS", color = SynthColors.Accent, fontSize = 11.sp, fontWeight = FontWeight.Bold,
                letterSpacing = 1.5.sp, modifier = Modifier.padding(end = 6.dp))
            for (i in 0 until Slots.TOTAL) {
                val selected = i == slot
                val target = LearnTarget.Macro(i)
                val learning = vm.learn.learning == target
                val cc = vm.learn.ccFor(target)
                Column(horizontalAlignment = Alignment.CenterHorizontally) {
                    Text(
                        Slots.label(i),
                        color = if (selected || learning) SynthColors.Background else SynthColors.Text,
                        fontSize = 14.sp,
                        fontWeight = FontWeight.SemiBold,
                        modifier = Modifier
                            .background(
                                when {
                                    learning -> SynthColors.Accent2
                                    selected -> SynthColors.Accent
                                    else -> SynthColors.SurfaceHigh
                                },
                                RoundedCornerShape(6.dp),
                            )
                            // Long-press = MIDI learn (the way to put a hold button on a keyboard pad/button).
                            .pointerInput(i) {
                                detectTapGestures(onTap = { slot = i }, onLongPress = { vm.learn.start(target) })
                            }
                            .padding(horizontal = 10.dp, vertical = 6.dp),
                    )
                    if (cc != null) Text("CC$cc", color = SynthColors.TextDim, fontSize = 9.sp)
                }
            }
        }

        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Text("Name", color = SynthColors.TextDim, fontSize = 13.sp)
            BasicTextField(
                value = current.name,
                onValueChange = { vm.renameSlot(slot, it) },
                singleLine = true,
                textStyle = TextStyle(color = SynthColors.Text, fontSize = 15.sp, fontWeight = FontWeight.SemiBold),
                cursorBrush = SolidColor(SynthColors.Accent),
                modifier = Modifier
                    .width(140.dp)
                    .background(SynthColors.SurfaceHigh, RoundedCornerShape(6.dp))
                    .padding(horizontal = 8.dp, vertical = 6.dp),
            )
            Text(
                if (slot < Slots.MACROS) "knob adds amount × knob position" else "adds amount while held",
                color = SynthColors.TextDim,
                fontSize = 12.sp,
            )
        }

        Column(
            Modifier
                .fillMaxWidth()
                .weight(1f)
                .verticalScroll(rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(2.dp),
        ) {
            current.assigns.forEachIndexed { index, assign ->
                AssignRow(
                    vm = vm,
                    assign = assign,
                    onChange = { vm.setAssign(slot, index, it) },
                    onRemove = { vm.removeAssign(slot, index) },
                )
            }
            if (current.assigns.size < Slots.MAX_ASSIGNS) {
                Text(
                    "+ Add parameter",
                    color = SynthColors.Accent,
                    fontSize = 14.sp,
                    fontWeight = FontWeight.SemiBold,
                    modifier = Modifier
                        .clickable { vm.addAssign(slot) }
                        .padding(vertical = 8.dp, horizontal = 4.dp),
                )
            }
        }
    }
}

@Composable
private fun AssignRow(
    vm: SynthViewModel,
    assign: MacroAssign,
    onChange: (MacroAssign) -> Unit,
    onRemove: () -> Unit,
) {
    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        ParamPicker(vm, vm.registry.params[assign.paramId]) { onChange(assign.copy(paramId = it.id)) }
        Slider(
            value = assign.amount,
            onValueChange = { onChange(assign.copy(amount = it)) },
            valueRange = -1f..1f,
            colors = SliderDefaults.colors(
                thumbColor = SynthColors.Accent,
                activeTrackColor = SynthColors.Accent,
                inactiveTrackColor = SynthColors.Track,
            ),
            modifier = Modifier.weight(1f),
        )
        Text("%+.0f%%".format(assign.amount * 100f), color = SynthColors.Text, fontSize = 14.sp,
            modifier = Modifier.width(52.dp))
        Text(
            "✕",
            color = SynthColors.TextDim,
            fontSize = 18.sp,
            modifier = Modifier
                .clickable(onClick = onRemove)
                .padding(horizontal = 10.dp, vertical = 4.dp),
        )
    }
}

@Composable
private fun ParamPicker(vm: SynthViewModel, selected: ParamInfo, onPick: (ParamInfo) -> Unit) {
    var open by remember { mutableStateOf(false) }
    Box {
        Text(
            paramLabel(selected),
            color = SynthColors.Text,
            fontSize = 14.sp,
            modifier = Modifier
                .width(170.dp)
                .background(SynthColors.SurfaceHigh, RoundedCornerShape(6.dp))
                .clickable { open = true }
                .padding(horizontal = 10.dp, vertical = 8.dp),
        )
        DropdownMenu(expanded = open, onDismissRequest = { open = false }) {
            vm.registry.params
                .filter { it.key != "master.volume" && it.key != "voice.mode" }
                .forEach { p ->
                    DropdownMenuItem(
                        text = { Text(paramLabel(p)) },
                        onClick = {
                            onPick(p)
                            open = false
                        },
                    )
                }
        }
    }
}

private val GROUP_NAMES = mapOf(
    "osc1" to "Osc 1", "osc2" to "Osc 2", "filter" to "Filter", "amp" to "Amp env", "fenv" to "Filt env",
    "lfo" to "LFO", "delay" to "Delay", "reverb" to "Reverb", "midi" to "MIDI", "master" to "Master",
)

fun paramLabel(p: ParamInfo): String {
    val group = p.key.substringBefore('.')
    return "${GROUP_NAMES[group] ?: group} · ${p.name}"
}
