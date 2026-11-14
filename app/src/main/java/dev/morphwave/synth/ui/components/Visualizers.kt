package dev.morphwave.synth.ui.components

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import dev.morphwave.synth.ui.SynthColors
import kotlin.math.log10
import kotlin.math.pow
import kotlin.math.sqrt

@Composable
private fun VizPanel(title: String, modifier: Modifier, content: @Composable () -> Unit) {
    Box(modifier.background(SynthColors.Surface, RoundedCornerShape(12.dp))) {
        content()
        Text(
            title.uppercase(),
            color = SynthColors.TextDim,
            fontSize = 10.sp,
            fontWeight = FontWeight.Bold,
            letterSpacing = 1.2.sp,
            modifier = Modifier
                .align(Alignment.TopStart)
                .padding(start = 10.dp, top = 6.dp),
        )
    }
}

/** One cycle of the current oscillator mix (values -1..1). */
@Composable
fun WaveformView(samples: FloatArray, modifier: Modifier = Modifier) {
    VizPanel("Wave", modifier) {
        Canvas(Modifier.fillMaxSize().padding(horizontal = 8.dp, vertical = 10.dp)) {
            val mid = size.height / 2f
            drawLine(SynthColors.Track, Offset(0f, mid), Offset(size.width, mid), strokeWidth = 1.5f)
            if (samples.size < 2) return@Canvas
            val path = Path()
            samples.forEachIndexed { i, s ->
                val x = size.width * i / (samples.size - 1)
                val y = mid - s * mid * 0.9f
                if (i == 0) path.moveTo(x, y) else path.lineTo(x, y)
            }
            drawPath(path, SynthColors.Accent, style = Stroke(width = 2.5.dp.toPx(), join = StrokeJoin.Round))
        }
    }
}

/**
 * Magnitude response of the state-variable filter (analog prototype) at the current cutoff,
 * resonance and mode. UI drawing only — the audio path never runs on the JVM.
 */
@Composable
fun FilterCurveView(cutoff: Float, resonance: Float, mode: Int, modifier: Modifier = Modifier) {
    VizPanel("Filter", modifier) {
        Canvas(Modifier.fillMaxSize().padding(horizontal = 8.dp, vertical = 10.dp)) {
            val k = 2f - 1.97f * resonance
            val fMin = 20f
            val fMax = 20000f
            val dbTop = 24f
            val dbBottom = -36f
            fun yFor(db: Float) = size.height * (dbTop - db.coerceIn(dbBottom, dbTop)) / (dbTop - dbBottom)

            drawLine(SynthColors.Track, Offset(0f, yFor(0f)), Offset(size.width, yFor(0f)), strokeWidth = 1.5f)
            val cx = size.width * (log10(cutoff / fMin) / log10(fMax / fMin))
            drawLine(SynthColors.Accent2.copy(alpha = 0.5f), Offset(cx, 0f), Offset(cx, size.height), strokeWidth = 1.5f)

            val n = 96
            val line = Path()
            val fill = Path()
            for (i in 0..n) {
                val f = fMin * (fMax / fMin).pow(i / n.toFloat())
                val w = f / cutoff
                val re = 1f - w * w
                val im = k * w
                val den = sqrt(re * re + im * im).coerceAtLeast(1e-6f)
                val mag = when (mode) {
                    1 -> k * w / den   // band-pass (unity peak)
                    2 -> w * w / den   // high-pass
                    else -> 1f / den   // low-pass
                }
                val db = 20f * log10(mag.coerceAtLeast(1e-5f))
                val x = size.width * i / n
                val y = yFor(db)
                if (i == 0) {
                    line.moveTo(x, y)
                    fill.moveTo(x, size.height)
                    fill.lineTo(x, y)
                } else {
                    line.lineTo(x, y)
                    fill.lineTo(x, y)
                }
            }
            fill.lineTo(size.width, size.height)
            fill.close()
            drawPath(fill, Brush.verticalGradient(listOf(SynthColors.Accent.copy(alpha = 0.35f), Color.Transparent)))
            drawPath(line, SynthColors.Accent, style = Stroke(width = 2.5.dp.toPx(), join = StrokeJoin.Round))
        }
    }
}
