package dev.morphwave.synth.ui.screens

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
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
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import dev.morphwave.synth.SynthViewModel
import dev.morphwave.synth.engine.NativeEngine
import dev.morphwave.synth.midi.LearnTarget
import dev.morphwave.synth.model.Corners
import dev.morphwave.synth.model.Slots
import dev.morphwave.synth.ui.SynthColors
import dev.morphwave.synth.ui.components.CornerColors
import dev.morphwave.synth.ui.components.FilterCurveView
import dev.morphwave.synth.ui.components.HoldButton
import dev.morphwave.synth.ui.components.Knob
import dev.morphwave.synth.ui.components.KnobLabelHeight
import dev.morphwave.synth.ui.components.MorphPad
import dev.morphwave.synth.ui.components.WaveformView
import kotlinx.coroutines.delay

private val ChipHeight = 40.dp
private const val VIZ_CUTOFF = 8
private const val VIZ_RESO = 9
private const val VIZ_MODE = 10

/**
 * Live performance screen: corner buttons + tilt (left), morph pad, 4 macro knobs,
 * waveform/filter view and 4 hold buttons (right). No menus — every control is a direct touch.
 */
@Composable
fun PerformPage(vm: SynthViewModel) {
    var toast by remember { mutableStateOf<String?>(null) }
    LaunchedEffect(toast) {
        if (toast != null) {
            delay(1600)
            toast = null
        }
    }

    // Visualisation data, refreshed ~25x per second while this page is on screen.
    var wave by remember { mutableStateOf(FloatArray(0)) }
    var viz by remember { mutableStateOf(FloatArray(12)) }
    LaunchedEffect(Unit) {
        while (true) {
            wave = NativeEngine.nativeGetWaveform(160)
            viz = NativeEngine.nativeGetViz()
            delay(40)
        }
    }

    BoxWithConstraints(Modifier.fillMaxSize()) {
        val padSide = minOf(maxHeight, maxWidth * 0.34f)
        val knobSize = minOf((maxHeight - (KnobLabelHeight + 12.dp) * 2) / 2, maxWidth * 0.11f).coerceAtLeast(52.dp)

        Row(
            Modifier.fillMaxSize(),
            horizontalArrangement = Arrangement.spacedBy(14.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            // ---- left column: corners (tap = go, long-press = save), tilt, pad-axis learn
            Column(verticalArrangement = Arrangement.spacedBy(6.dp), horizontalAlignment = Alignment.CenterHorizontally) {
                for (row in 0 until 2) {
                    Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        CornerChip(vm, row * 2) { toast = it }
                        CornerChip(vm, row * 2 + 1) { toast = it }
                    }
                }
                Text("hold = save", color = SynthColors.TextDim, fontSize = 10.sp)
                SmallButton(
                    text = if (vm.tiltEnabled) "TILT ON" else "TILT",
                    active = vm.tiltEnabled,
                    width = 110.dp,
                    onTap = {
                        if (!vm.tiltAvailable) toast = "No tilt sensor on this phone"
                        else vm.setTiltOn(!vm.tiltEnabled)
                    },
                )
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    AxisLearnChip(vm, "X", LearnTarget.MorphX) { toast = it }
                    AxisLearnChip(vm, "Y", LearnTarget.MorphY) { toast = it }
                }
            }

            MorphPad(vm.morphX, vm.morphY, vm::setMorph, Modifier.size(padSide))

            // ---- macro knobs 2x2 (long-press = MIDI learn)
            Column(
                Modifier.fillMaxHeight(),
                verticalArrangement = Arrangement.spacedBy(10.dp, Alignment.CenterVertically),
            ) {
                for (row in 0 until 2) {
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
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
                                learnTarget = LearnTarget.Macro(slot),
                            )
                        }
                    }
                }
            }

            // ---- visualisation + hold buttons
            Column(
                Modifier
                    .weight(1f)
                    .fillMaxHeight(),
                verticalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                Row(
                    Modifier
                        .fillMaxWidth()
                        .weight(0.9f),
                    horizontalArrangement = Arrangement.spacedBy(8.dp),
                ) {
                    WaveformView(wave, Modifier.weight(1f).fillMaxHeight())
                    FilterCurveView(
                        cutoff = viz[VIZ_CUTOFF].coerceAtLeast(20f),
                        resonance = viz[VIZ_RESO],
                        mode = viz[VIZ_MODE].toInt(),
                        modifier = Modifier.weight(1f).fillMaxHeight(),
                    )
                }
                for (row in 0 until 2) {
                    Row(
                        Modifier
                            .fillMaxWidth()
                            .weight(1f),
                        horizontalArrangement = Arrangement.spacedBy(8.dp),
                    ) {
                        for (col in 0 until 2) {
                            val h = row * 2 + col
                            HoldButton(
                                label = vm.macroSlots[Slots.MACROS + h].name,
                                onChange = { vm.setHold(h, it) },
                                modifier = Modifier
                                    .weight(1f)
                                    .fillMaxHeight(),
                            )
                        }
                    }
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
            .background(if (near) CornerColors[corner] else SynthColors.Surface, RoundedCornerShape(8.dp))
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

/** Long-press to MIDI-learn one axis of the morph pad. */
@Composable
private fun AxisLearnChip(vm: SynthViewModel, axis: String, target: LearnTarget, onToast: (String) -> Unit) {
    val learning = vm.learn.learning == target
    val cc = vm.learn.ccFor(target)
    SmallButton(
        text = if (learning) "$axis: MIDI?" else if (cc != null) "$axis CC$cc" else "$axis ⇄",
        active = learning,
        width = 52.dp,
        fontSize = 11.sp,
        onTap = { onToast("Long-press to MIDI-learn the pad's $axis axis") },
        onLongPress = { vm.learn.start(target) },
    )
}

@Composable
private fun SmallButton(
    text: String,
    active: Boolean,
    width: Dp,
    onTap: () -> Unit,
    onLongPress: (() -> Unit)? = null,
    fontSize: androidx.compose.ui.unit.TextUnit = 13.sp,
) {
    Box(
        Modifier
            .width(width)
            .height(34.dp)
            .background(if (active) SynthColors.Accent2 else SynthColors.Surface, RoundedCornerShape(8.dp))
            .border(1.dp, if (active) SynthColors.Accent2 else Color.Transparent, RoundedCornerShape(8.dp))
            .pointerInput(onLongPress) {
                detectTapGestures(onTap = { onTap() }, onLongPress = onLongPress?.let { lp -> { lp() } })
            },
        contentAlignment = Alignment.Center,
    ) {
        Text(
            text,
            color = if (active) SynthColors.Background else SynthColors.Text,
            fontSize = fontSize,
            fontWeight = FontWeight.Bold,
            maxLines = 1,
        )
    }
}

private fun nearCorner(x: Float, y: Float, corner: Int): Boolean {
    val (cx, cy) = Corners.positions[corner]
    return kotlin.math.abs(x - cx) < 0.05f && kotlin.math.abs(y - cy) < 0.05f
}
