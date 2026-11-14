package dev.morphwave.synth.ui.screens

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.pager.HorizontalPager
import androidx.compose.foundation.pager.rememberPagerState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.getValue
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import dev.morphwave.synth.SynthViewModel
import dev.morphwave.synth.engine.EngineStats
import dev.morphwave.synth.midi.LocalMidiLearn
import dev.morphwave.synth.midi.MidiStatus
import dev.morphwave.synth.ui.SynthColors
import dev.morphwave.synth.ui.components.PianoStrip
import kotlinx.coroutines.launch

private val PAGES = listOf("Play", "Osc", "Filter", "Mod", "FX", "Presets")

@Composable
fun MainScreen(vm: SynthViewModel) {
    val midi by vm.midi.status.collectAsStateWithLifecycle()
    val stats by vm.stats.collectAsStateWithLifecycle()
    val pager = rememberPagerState { PAGES.size }
    val scope = rememberCoroutineScope()

    CompositionLocalProvider(LocalMidiLearn provides vm.learn) {
        Box(Modifier.fillMaxSize().background(SynthColors.Background)) {
            Column(
                Modifier
                    .fillMaxSize()
                    .padding(horizontal = 20.dp, vertical = 8.dp),
                verticalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                TopBar(
                    page = pager.currentPage,
                    onPage = { scope.launch { pager.animateScrollToPage(it) } },
                    midi = midi,
                    stats = stats,
                    onMidiTap = { vm.midi.rescan() },
                )

                HorizontalPager(
                    state = pager,
                    modifier = Modifier
                        .fillMaxWidth()
                        .weight(1f),
                ) { page ->
                    when (page) {
                        0 -> PerformPage(vm)
                        1 -> OscillatorPage(vm)
                        2 -> FilterEnvPage(vm)
                        3 -> ModulationPage(vm)
                        4 -> EffectsPage(vm)
                        5 -> PresetsPage(vm)
                    }
                }

                // The on-screen keys are only a fallback for testing without a MIDI keyboard.
                if (midi !is MidiStatus.Connected) {
                    PianoStrip(
                        firstNote = 48,
                        octaves = 2,
                        onNoteOn = { vm.noteOn(it) },
                        onNoteOff = { vm.noteOff(it) },
                        modifier = Modifier
                            .fillMaxWidth()
                            .height(88.dp),
                    )
                }
            }

            vm.learn.learning?.let { target ->
                LearnBanner(
                    label = vm.learnLabel(target),
                    mappedCc = vm.learn.ccFor(target),
                    onClear = {
                        vm.learn.clear(target)
                        vm.learn.cancel()
                    },
                    onCancel = { vm.learn.cancel() },
                    modifier = Modifier.align(Alignment.TopCenter),
                )
            }
        }
    }
}

@Composable
private fun LearnBanner(
    label: String,
    mappedCc: Int?,
    onClear: () -> Unit,
    onCancel: () -> Unit,
    modifier: Modifier = Modifier,
) {
    Row(
        modifier
            .padding(top = 6.dp)
            .background(SynthColors.Accent2, RoundedCornerShape(12.dp))
            .padding(start = 18.dp, end = 6.dp, top = 6.dp, bottom = 6.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Text("MIDI LEARN", color = SynthColors.Background, fontSize = 13.sp, fontWeight = FontWeight.Bold)
        Text("Move a knob or fader on your keyboard → $label", color = SynthColors.Background, fontSize = 15.sp)
        if (mappedCc != null) {
            BannerButton("Remove CC$mappedCc", onClear)
        }
        BannerButton("Cancel", onCancel)
    }
}

@Composable
private fun BannerButton(text: String, onClick: () -> Unit) {
    Text(
        text,
        color = SynthColors.Text,
        fontSize = 14.sp,
        fontWeight = FontWeight.SemiBold,
        modifier = Modifier
            .background(SynthColors.Background, RoundedCornerShape(8.dp))
            .clickable(onClick = onClick)
            .padding(horizontal = 14.dp, vertical = 8.dp),
    )
}

@Composable
private fun TopBar(
    page: Int,
    onPage: (Int) -> Unit,
    midi: MidiStatus,
    stats: EngineStats,
    onMidiTap: () -> Unit,
) {
    Row(
        Modifier.fillMaxWidth(),
        horizontalArrangement = Arrangement.spacedBy(8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        PAGES.forEachIndexed { i, title ->
            val selected = i == page
            Text(
                title,
                color = if (selected) SynthColors.Background else SynthColors.TextDim,
                fontSize = 14.sp,
                fontWeight = FontWeight.SemiBold,
                modifier = Modifier
                    .background(if (selected) SynthColors.Accent else SynthColors.Surface, RoundedCornerShape(8.dp))
                    .clickable { onPage(i) }
                    .padding(horizontal = 14.dp, vertical = 8.dp),
            )
        }
        Spacer(Modifier.weight(1f))

        val (dot, text) = when (midi) {
            MidiStatus.Unavailable -> SynthColors.Bad to "MIDI unsupported"
            MidiStatus.NoDevice -> SynthColors.TextDim to "No MIDI keyboard"
            is MidiStatus.Connecting -> SynthColors.Warn to "Connecting…"
            is MidiStatus.Connected -> SynthColors.Ok to midi.name
            is MidiStatus.Failed -> SynthColors.Bad to "MIDI failed — tap to retry"
        }
        Chip(Modifier.clickable(onClick = onMidiTap)) {
            Box(Modifier.size(10.dp).background(dot, CircleShape))
            Text(
                text,
                color = SynthColors.Text,
                fontSize = 13.sp,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
                modifier = Modifier.widthIn(max = 140.dp),
            )
        }
        Chip {
            if (!stats.running) {
                Text("audio stopped", color = SynthColors.Bad, fontSize = 12.sp)
            } else {
                Box(
                    Modifier
                        .size(10.dp)
                        .background(if (stats.exclusive) SynthColors.Ok else SynthColors.Warn, CircleShape)
                )
                Text(
                    "%.0f ms · xr %d · cpu %.0f%% · v %d".format(
                        stats.latencyMs.coerceAtLeast(stats.bufferMs), stats.xruns,
                        stats.cpuLoad * 100f, stats.activeVoices,
                    ),
                    color = SynthColors.TextDim,
                    fontSize = 12.sp,
                    maxLines = 1,
                )
            }
        }
    }
}

@Composable
private fun Chip(modifier: Modifier = Modifier, content: @Composable () -> Unit) {
    Row(
        modifier
            .background(SynthColors.Surface, RoundedCornerShape(8.dp))
            .padding(horizontal = 10.dp, vertical = 8.dp),
        horizontalArrangement = Arrangement.spacedBy(8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) { content() }
}
