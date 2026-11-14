package dev.morphwave.synth.ui.components

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.gestures.detectDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import dev.morphwave.synth.engine.ParamInfo
import dev.morphwave.synth.midi.LearnTarget
import dev.morphwave.synth.midi.LocalMidiLearn
import dev.morphwave.synth.ui.SynthColors
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.min
import kotlin.math.sin

private const val START_ANGLE = 135f
private const val SWEEP = 270f

/** Height a knob needs beyond its dial for the label underneath. */
val KnobLabelHeight = 24.dp

/**
 * Large touch knob. Drag up/right to increase, down/left to decrease (one full sweep ≈ 220 dp).
 * Double-tap resets to the default value.
 */
@Composable
fun Knob(
    label: String,
    normalized: Float,
    valueText: String,
    onChange: (Float) -> Unit,
    onReset: () -> Unit,
    modifier: Modifier = Modifier,
    size: Dp = 96.dp,
    bipolar: Boolean = false,
    learnTarget: LearnTarget? = null,
) {
    val learn = LocalMidiLearn.current
    val isLearning = learnTarget != null && learn?.learning == learnTarget
    val mappedCc = learnTarget?.let { learn?.ccFor(it) }
    val target by rememberUpdatedState(learnTarget)
    val current by rememberUpdatedState(normalized)
    val change by rememberUpdatedState(onChange)
    val reset by rememberUpdatedState(onReset)
    var acc by remember { mutableFloatStateOf(0f) }
    // Shrink long values ("Harmonics", "Position") so they stay inside small dials.
    val fit = (6.5f / valueText.length.coerceAtLeast(1)).coerceAtMost(1f)
    val valueSize = ((size.value * 0.16f).coerceIn(11f, 16f) * fit).coerceAtLeast(9f).sp
    val labelSize = (size.value * 0.2f).coerceIn(11f, 13f).sp

    Column(
        modifier = modifier.width(size + 8.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.spacedBy(2.dp),
    ) {
        Box(
            modifier = Modifier
                .size(size)
                .pointerInput(Unit) {
                    val fullSweepPx = 220.dp.toPx()
                    detectDragGestures(onDragStart = { acc = current }) { pc, drag ->
                        pc.consume()
                        acc = (acc + (drag.x - drag.y) / fullSweepPx).coerceIn(0f, 1f)
                        change(acc)
                    }
                }
                .pointerInput(Unit) {
                    detectTapGestures(
                        onDoubleTap = { reset() },
                        onLongPress = { target?.let { t -> learn?.start(t) } },
                    )
                },
            contentAlignment = Alignment.Center,
        ) {
            Canvas(Modifier.size(size)) {
                if (isLearning) {
                    drawCircle(SynthColors.Accent2.copy(alpha = 0.25f), radius = this.size.minDimension / 2f)
                }
                val stroke = this.size.minDimension * 0.09f
                val d = this.size.minDimension - stroke
                val topLeft = Offset((this.size.width - d) / 2f, (this.size.height - d) / 2f)
                val arcSize = Size(d, d)
                drawArc(SynthColors.Track, START_ANGLE, SWEEP, false, topLeft, arcSize,
                    style = Stroke(stroke, cap = StrokeCap.Round))
                val v = normalized.coerceIn(0f, 1f)
                if (bipolar) {
                    val mid = START_ANGLE + SWEEP / 2f
                    val end = START_ANGLE + SWEEP * v
                    drawArc(SynthColors.Accent, min(mid, end), abs(end - mid), false,
                        topLeft, arcSize, style = Stroke(stroke, cap = StrokeCap.Round))
                } else {
                    drawArc(SynthColors.Accent, START_ANGLE, SWEEP * v, false, topLeft, arcSize,
                        style = Stroke(stroke, cap = StrokeCap.Round))
                }
                val angle = Math.toRadians((START_ANGLE + SWEEP * v).toDouble())
                val r = d / 2f
                val c = center
                drawLine(
                    SynthColors.Text,
                    start = Offset(c.x + (r * 0.55f) * cos(angle).toFloat(), c.y + (r * 0.55f) * sin(angle).toFloat()),
                    end = Offset(c.x + (r * 0.85f) * cos(angle).toFloat(), c.y + (r * 0.85f) * sin(angle).toFloat()),
                    strokeWidth = stroke * 0.55f,
                    cap = StrokeCap.Round,
                )
            }
            Text(
                valueText,
                color = SynthColors.Text,
                fontSize = valueSize,
                fontWeight = FontWeight.SemiBold,
                maxLines = 1,
                overflow = TextOverflow.Clip,
            )
            if (mappedCc != null || isLearning) {
                Text(
                    if (isLearning) "MIDI?" else "CC$mappedCc",
                    color = if (isLearning) SynthColors.Accent2 else SynthColors.TextDim,
                    fontSize = 9.sp,
                    fontWeight = FontWeight.Bold,
                    modifier = Modifier.align(Alignment.BottomCenter),
                )
            }
        }
        Text(label, color = SynthColors.TextDim, fontSize = labelSize, maxLines = 1, overflow = TextOverflow.Ellipsis)
    }
}

/** Knob bound directly to an engine parameter. */
@Composable
fun ParamKnob(
    info: ParamInfo,
    value: Float,
    onValue: (Float) -> Unit,
    modifier: Modifier = Modifier,
    size: Dp = 96.dp,
    label: String = info.name,
    format: (Float) -> String = { formatParam(info, it) },
) {
    Knob(
        label = label,
        normalized = info.toNormalized(value),
        valueText = format(value),
        onChange = { onValue(info.fromNormalized(it)) },
        onReset = { onValue(info.default) },
        modifier = modifier,
        size = size,
        bipolar = info.bipolar,
        learnTarget = LearnTarget.Param(info.id),
    )
}

fun formatParam(info: ParamInfo, v: Float): String = when {
    info.unit == "st" -> "±%.0f".format(v)
    info.stepped ->v.toInt().let { if (info.bipolar && it > 0) "+$it" else "$it" }
    info.unit == "%" -> if (info.bipolar) "%+.0f%%".format(v * 100f) else "%.0f%%".format(v * 100f)
    info.unit == "s" -> when {
        v < 0.995f -> "%.0f ms".format(v * 1000f)
        v < 9.95f -> "%.2f s".format(v)
        else -> "%.1f s".format(v)
    }
    info.unit == "Hz" -> if (v >= 1000f) "%.1fk".format(v / 1000f) else "%.0f Hz".format(v)
    info.unit == "ct" -> "%+.0f ct".format(v)
    else -> "%.2f".format(v)
}
