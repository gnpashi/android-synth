package dev.morphwave.synth.ui.components

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.unit.dp
import dev.morphwave.synth.ui.SynthColors

val CornerColors = listOf(
    Color(0xFF5CE1E6),  // A
    Color(0xFFFFB454),  // B
    Color(0xFFB58CFF),  // C
    Color(0xFF5BD68A),  // D
)

/**
 * XY pad whose four corners are the four snapshots. Touch anywhere to jump, drag to morph.
 * x and y are 0..1 with (0,0) = top-left (corner A).
 */
@Composable
fun MorphPad(x: Float, y: Float, onMove: (Float, Float) -> Unit, modifier: Modifier = Modifier) {
    val move by rememberUpdatedState(onMove)
    Canvas(
        modifier
            .pointerInput(Unit) {
                fun report(p: Offset) = move(
                    (p.x / size.width).coerceIn(0f, 1f),
                    (p.y / size.height).coerceIn(0f, 1f),
                )
                awaitEachGesture {
                    val down = awaitFirstDown()
                    down.consume()
                    report(down.position)
                    while (true) {
                        val event = awaitPointerEvent()
                        val change = event.changes.firstOrNull { it.id == down.id } ?: break
                        if (!change.pressed) break
                        change.consume()
                        report(change.position)
                    }
                }
            }
            .then(Modifier.fillMaxSize())
    ) {
        val r = CornerRadius(18.dp.toPx(), 18.dp.toPx())
        drawRoundRect(SynthColors.Surface, cornerRadius = r)
        // Soft colour glow from each corner
        val corners = listOf(Offset(0f, 0f), Offset(size.width, 0f), Offset(0f, size.height), Offset(size.width, size.height))
        corners.forEachIndexed { i, c ->
            drawRoundRect(
                Brush.radialGradient(
                    listOf(CornerColors[i].copy(alpha = 0.35f), Color.Transparent),
                    center = c,
                    radius = size.minDimension * 0.75f,
                ),
                cornerRadius = r,
            )
        }
        // Grid
        for (k in 1..3) {
            val gx = size.width * k / 4f
            val gy = size.height * k / 4f
            drawLine(SynthColors.Track, Offset(gx, 0f), Offset(gx, size.height), strokeWidth = 1.5f)
            drawLine(SynthColors.Track, Offset(0f, gy), Offset(size.width, gy), strokeWidth = 1.5f)
        }
        drawRoundRect(SynthColors.Track, cornerRadius = r, style = Stroke(2f))
        // Crosshair + puck
        val p = Offset(x * size.width, y * size.height)
        drawLine(SynthColors.Text.copy(alpha = 0.25f), Offset(p.x, 0f), Offset(p.x, size.height), strokeWidth = 2f)
        drawLine(SynthColors.Text.copy(alpha = 0.25f), Offset(0f, p.y), Offset(size.width, p.y), strokeWidth = 2f)
        drawCircle(SynthColors.Text, radius = size.minDimension * 0.045f, center = p)
        drawCircle(SynthColors.Background, radius = size.minDimension * 0.025f, center = p)
    }
}
