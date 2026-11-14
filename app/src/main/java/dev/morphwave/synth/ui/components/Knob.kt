package dev.morphwave.synth.ui.components

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.gestures.detectDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.size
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
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import dev.morphwave.synth.engine.ParamInfo
import dev.morphwave.synth.ui.SynthColors
import kotlin.math.cos
import kotlin.math.min
import kotlin.math.sin

private const val START_ANGLE = 135f
private const val SWEEP = 270f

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
    size: Dp = 112.dp,
    bipolar: Boolean = false,
) {
    val current by rememberUpdatedState(normalized)
    val change by rememberUpdatedState(onChange)
    val reset by rememberUpdatedState(onReset)
    var acc by remember { mutableFloatStateOf(0f) }

    Column(
        modifier = modifier,
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.spacedBy(4.dp),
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
                    detectTapGestures(onDoubleTap = { reset() })
                },
            contentAlignment = Alignment.Center,
        ) {
            Canvas(Modifier.size(size)) {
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
                    drawArc(SynthColors.Accent, min(mid, end), kotlin.math.abs(end - mid), false,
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
                    start = Offset(c.x + (r * 0.35f) * cos(angle).toFloat(), c.y + (r * 0.35f) * sin(angle).toFloat()),
                    end = Offset(c.x + (r * 0.78f) * cos(angle).toFloat(), c.y + (r * 0.78f) * sin(angle).toFloat()),
                    strokeWidth = stroke * 0.55f,
                    cap = StrokeCap.Round,
                )
            }
            Text(valueText, color = SynthColors.Text, fontSize = 15.sp, fontWeight = FontWeight.SemiBold)
        }
        Text(label, color = SynthColors.TextDim, fontSize = 14.sp)
    }
}

/** Knob bound directly to an engine parameter. */
@Composable
fun ParamKnob(
    info: ParamInfo,
    value: Float,
    onValue: (Float) -> Unit,
    modifier: Modifier = Modifier,
    size: Dp = 112.dp,
    label: String = info.name,
    format: (Float) -> String = { defaultFormat(info, it) },
) {
    Knob(
        label = label,
        normalized = info.toNormalized(value),
        valueText = format(value),
        onChange = { onValue(info.fromNormalized(it)) },
        onReset = { onValue(info.default) },
        modifier = modifier,
        size = size,
        bipolar = info.min < 0f && info.max > 0f,
    )
}

fun defaultFormat(info: ParamInfo, v: Float): String = when {
    info.stepped -> v.toInt().let { if (info.min < 0 && it > 0) "+$it" else "$it" }
    info.max - info.min > 20f -> "%.0f".format(v)
    info.max <= 1f && info.min >= 0f -> "%.0f%%".format(v * 100f)
    else -> "%.2f".format(v)
}
