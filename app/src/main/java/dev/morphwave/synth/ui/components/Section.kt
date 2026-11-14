package dev.morphwave.synth.ui.components

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import dev.morphwave.synth.ui.SynthColors

/** Vertical space a Section adds around its knobs (title + padding). */
val SectionChrome = 34.dp

/** Titled panel holding a row of knobs. */
@Composable
fun Section(title: String, modifier: Modifier = Modifier, content: @Composable RowScope.() -> Unit) {
    Column(
        modifier
            .background(SynthColors.Surface, RoundedCornerShape(12.dp))
            .padding(horizontal = 8.dp, vertical = 6.dp),
        verticalArrangement = Arrangement.spacedBy(4.dp),
    ) {
        Text(
            title.uppercase(),
            color = SynthColors.Accent,
            fontSize = 11.sp,
            fontWeight = FontWeight.Bold,
            letterSpacing = 1.5.sp,
            modifier = Modifier.padding(start = 4.dp),
        )
        Row(horizontalArrangement = Arrangement.spacedBy(2.dp), content = content)
    }
}

/**
 * Picks a knob size so [rows] rows of at most [maxPerRow] knobs fit in the given space.
 * Each knob column is (size + 8dp) wide; each section adds ~16dp horizontal padding.
 */
fun knobSizeFor(width: Dp, height: Dp, rows: Int, maxPerRow: Int, sectionsPerRow: Int): Dp {
    val byHeight = (height - (SectionChrome + KnobLabelHeight + 8.dp) * rows) / rows
    val byWidth = (width - 16.dp * sectionsPerRow - 12.dp * (sectionsPerRow - 1)) / maxPerRow - 10.dp
    return minOf(byHeight, byWidth).coerceIn(48.dp, 120.dp)
}
