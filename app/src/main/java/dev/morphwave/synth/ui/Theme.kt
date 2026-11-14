package dev.morphwave.synth.ui

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.unit.LayoutDirection

object SynthColors {
    val Background = Color(0xFF0E0F13)
    val Surface = Color(0xFF181A21)
    val SurfaceHigh = Color(0xFF22252E)
    val Track = Color(0xFF2C3039)
    val Accent = Color(0xFF5CE1E6)
    val Accent2 = Color(0xFFFFB454)
    val Text = Color(0xFFE8EAF0)
    val TextDim = Color(0xFF8A90A0)
    val Ok = Color(0xFF5BD68A)
    val Warn = Color(0xFFFFC857)
    val Bad = Color(0xFFFF6B6B)
}

/**
 * The instrument layout is always left-to-right (low notes on the left, knobs in signal-flow
 * order), even when the device language is RTL such as Hebrew.
 */
@Composable
fun MorphwaveTheme(content: @Composable () -> Unit) {
    CompositionLocalProvider(LocalLayoutDirection provides LayoutDirection.Ltr) {
        MorphwaveMaterialTheme(content)
    }
}

@Composable
private fun MorphwaveMaterialTheme(content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = darkColorScheme(
            primary = SynthColors.Accent,
            secondary = SynthColors.Accent2,
            background = SynthColors.Background,
            surface = SynthColors.Surface,
            onBackground = SynthColors.Text,
            onSurface = SynthColors.Text,
        ),
        content = content,
    )
}
