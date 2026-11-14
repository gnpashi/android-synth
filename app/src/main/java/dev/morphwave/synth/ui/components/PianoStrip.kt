package dev.morphwave.synth.ui.components

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.unit.dp
import dev.morphwave.synth.ui.SynthColors

private val WHITE_OFFSETS = intArrayOf(0, 2, 4, 5, 7, 9, 11)
// Black key semitone offset -> index of the white key it sits after
private val BLACK_KEYS = listOf(1 to 0, 3 to 1, 6 to 3, 8 to 4, 10 to 5)

/** On-screen test keyboard, so audio can be checked without a MIDI keyboard. */
@Composable
fun PianoStrip(
    firstNote: Int,
    octaves: Int,
    onNoteOn: (Int) -> Unit,
    onNoteOff: (Int) -> Unit,
    modifier: Modifier = Modifier,
) {
    val pressed = remember { mutableStateMapOf<Int, Boolean>() }
    BoxWithConstraints(modifier) {
        val whiteCount = octaves * 7
        val whiteW = maxWidth / whiteCount
        // White keys
        for (o in 0 until octaves) {
            WHITE_OFFSETS.forEachIndexed { i, semi ->
                val note = firstNote + o * 12 + semi
                Key(
                    note = note,
                    color = if (pressed[note] == true) SynthColors.Accent else Color(0xFFDADDE5),
                    modifier = Modifier
                        .offset(x = whiteW * (o * 7 + i))
                        .width(whiteW)
                        .fillMaxHeight(),
                    onDown = { pressed[it] = true; onNoteOn(it) },
                    onUp = { pressed.remove(it); onNoteOff(it) },
                )
            }
        }
        // Black keys on top
        for (o in 0 until octaves) {
            BLACK_KEYS.forEach { (semi, whiteIdx) ->
                val note = firstNote + o * 12 + semi
                Key(
                    note = note,
                    color = if (pressed[note] == true) SynthColors.Accent2 else Color(0xFF15171C),
                    modifier = Modifier
                        .offset(x = whiteW * (o * 7 + whiteIdx + 1) - whiteW * 0.3f)
                        .width(whiteW * 0.6f)
                        .fillMaxHeight(0.6f),
                    onDown = { pressed[it] = true; onNoteOn(it) },
                    onUp = { pressed.remove(it); onNoteOff(it) },
                )
            }
        }
    }
}

@Composable
private fun Key(
    note: Int,
    color: Color,
    modifier: Modifier,
    onDown: (Int) -> Unit,
    onUp: (Int) -> Unit,
) {
    Box(
        modifier
            .border(1.dp, SynthColors.Background, RoundedCornerShape(bottomStart = 6.dp, bottomEnd = 6.dp))
            .background(color, RoundedCornerShape(bottomStart = 6.dp, bottomEnd = 6.dp))
            .pointerInput(note) {
                awaitEachGesture {
                    awaitFirstDown().consume()
                    onDown(note)
                    do {
                        val event = awaitPointerEvent()
                        event.changes.forEach { it.consume() }
                    } while (event.changes.any { it.pressed })
                    onUp(note)
                }
            }
    ) {
        Box(Modifier.fillMaxSize())
    }
}
