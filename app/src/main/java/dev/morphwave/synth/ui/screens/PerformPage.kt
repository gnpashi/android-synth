package dev.morphwave.synth.ui.screens

import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import dev.morphwave.synth.SynthViewModel
import dev.morphwave.synth.model.Corners
import dev.morphwave.synth.model.Slots
import dev.morphwave.synth.ui.SynthColors
import dev.morphwave.synth.ui.components.CornerColors
import dev.morphwave.synth.ui.components.HoldButton
import dev.morphwave.synth.ui.components.Knob
import dev.morphwave.synth.ui.components.KnobLabelHeight
import dev.morphwave.synth.ui.components.MorphPad
import kotlinx.coroutines.delay

private val ChipHeight = 44.dp

/**
 * Live performance screen: morph pad (left), 4 macro knobs (centre), 4 hold buttons (right).
 * No menus here — everything is a direct, large touch control.
 */
@Composable
fun PerformPage(vm: SynthViewModel) {
    var toast by remember { mutableStateOf<String?>(null) }
    LaunchedEffect(toast) {
        if (toast != null) {
            delay(1500)
            toast = null
        }
    }

    BoxWithConstraints(Modifier.fillMaxSize()) {
        val padSide = minOf(maxHeight, maxWidth * 0.36f)
        val knobSize = minOf((maxHeight - (KnobLabelHeight + 12.dp) * 2) / 2, maxWidth * 0.12f).coerceAtLeast(52.dp)

        Row(
            Modifier.fillMaxSize(),
            horizontalArrangement = Arrangement.spacedBy(16.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            // ---- corner buttons laid out like the pad corners (tap = go there, long-press = save sound)
            Column(verticalArrangement = Arrangement.spacedBy(8.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                for (row in 0 until 2) {
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        CornerChip(vm, row * 2) { toast = it }
                        CornerChip(vm, row * 2 + 1) { toast = it }
                    }
                }
                Text("tap: go\nhold: save", color = SynthColors.TextDim, fontSize = 11.sp, lineHeight = 14.sp)
            }

            MorphPad(vm.morphX, vm.morphY, vm::setMorph, Modifier.size(padSide))

            // ---- macro knobs 2x2
            Column(
                Modifier.fillMaxHeight(),
                verticalArrangement = Arrangement.spacedBy(12.dp, Alignment.CenterVertically),
            ) {
                for (row in 0 until 2) {
                    Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                        for (col in 0 until 2) {
                            val slot = row * 2 + col
                            val v = vm.macroValues[slot]
                            Knob(
                                label = vm.macroSlots[slot].name,
                                normalized = v,
                                valueText = "%.0f%%".format(v * 100f),
                                onChange = { vm.setMacro(slot, it) },
                                onReset = { vm.setMacro(slot, 0f) },
                                size = knobSize,
                            )
                        }
                    }
                }
            }

            // ---- hold buttons
            Column(
                Modifier
                    .weight(1f)
                    .fillMaxHeight()
                    .padding(vertical = 4.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp),
            ) {
                for (h in 0 until Slots.HOLDS) {
                    HoldButton(
                        label = vm.macroSlots[Slots.MACROS + h].name,
                        onChange = { vm.setHold(h, it) },
                        modifier = Modifier
                            .fillMaxWidth()
                            .weight(1f),
                    )
                }
            }
        }

        toast?.let {
            Text(
                it,
                color = SynthColors.Background,
                fontSize = 15.sp,
                fontWeight = FontWeight.SemiBold,
                modifier = Modifier
                    .align(Alignment.BottomCenter)
                    .background(SynthColors.Accent, RoundedCornerShape(10.dp))
                    .padding(horizontal = 16.dp, vertical = 8.dp),
            )
        }
    }
}

@Composable
private fun CornerChip(vm: SynthViewModel, corner: Int, onToast: (String) -> Unit) {
    val near = nearCorner(vm.morphX, vm.morphY, corner)
    Box(
        Modifier
            .size(width = 52.dp, height = ChipHeight)
            .background(
                if (near) CornerColors[corner] else SynthColors.Surface,
                RoundedCornerShape(8.dp),
            )
            .pointerInput(corner) {
                detectTapGestures(
                    onTap = { vm.recallCorner(corner) },
                    onLongPress = {
                        vm.storeCorner(corner)
                        onToast("Current sound saved to ${Corners.names[corner]}")
                    },
                )
            },
        contentAlignment = Alignment.Center,
    ) {
        Text(
            Corners.names[corner],
            color = if (near) SynthColors.Background else CornerColors[corner],
            fontSize = 16.sp,
            fontWeight = FontWeight.Bold,
        )
    }
}

private fun nearCorner(x: Float, y: Float, corner: Int): Boolean {
    val (cx, cy) = Corners.positions[corner]
    return kotlin.math.abs(x - cx) < 0.05f && kotlin.math.abs(y - cy) < 0.05f
}
