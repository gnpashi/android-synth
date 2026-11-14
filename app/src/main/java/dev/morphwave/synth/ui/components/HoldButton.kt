package dev.morphwave.synth.ui.components

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import dev.morphwave.synth.ui.SynthColors

/** Momentary button: onChange(true) while a finger is down, onChange(false) on release. */
@Composable
fun HoldButton(label: String, onChange: (Boolean) -> Unit, modifier: Modifier = Modifier) {
    val change by rememberUpdatedState(onChange)
    var pressed by remember { mutableStateOf(false) }
    val shape = RoundedCornerShape(12.dp)
    Box(
        modifier
            .background(if (pressed) SynthColors.Accent2 else SynthColors.Surface, shape)
            .border(2.dp, if (pressed) SynthColors.Accent2 else SynthColors.Track, shape)
            .pointerInput(Unit) {
                awaitEachGesture {
                    awaitFirstDown().consume()
                    pressed = true
                    change(true)
                    try {
                        do {
                            val event = awaitPointerEvent()
                            event.changes.forEach { it.consume() }
                        } while (event.changes.any { it.pressed })
                    } finally {
                        // Also runs if the gesture is cancelled (e.g. the screen goes away).
                        pressed = false
                        change(false)
                    }
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        Text(
            label,
            color = if (pressed) SynthColors.Background else SynthColors.Text,
            fontSize = 16.sp,
            fontWeight = FontWeight.Bold,
        )
    }
}
