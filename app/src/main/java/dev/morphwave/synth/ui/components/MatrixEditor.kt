package dev.morphwave.synth.ui.components

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import dev.morphwave.synth.SynthViewModel
import dev.morphwave.synth.model.Matrix
import dev.morphwave.synth.model.ModRoute
import dev.morphwave.synth.ui.SynthColors

/** Right-hand panel of the Mod page: macro/hold editor or the mod matrix. */
@Composable
fun ModPanel(vm: SynthViewModel, modifier: Modifier = Modifier) {
    var tab by remember { mutableIntStateOf(0) }
    Column(modifier, verticalArrangement = Arrangement.spacedBy(6.dp)) {
        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            listOf("Macros & Holds", "Mod Matrix").forEachIndexed { i, label ->
                val sel = i == tab
                Text(
                    label,
                    color = if (sel) SynthColors.Background else SynthColors.TextDim,
                    fontSize = 13.sp,
                    fontWeight = FontWeight.SemiBold,
                    modifier = Modifier
                        .background(if (sel) SynthColors.Accent else SynthColors.Surface, RoundedCornerShape(6.dp))
                        .clickable { tab = i }
                        .padding(horizontal = 12.dp, vertical = 5.dp),
                )
            }
        }
        if (tab == 0) MacroEditor(vm, Modifier.weight(1f)) else MatrixEditor(vm, Modifier.weight(1f))
    }
}

/** Source -> destination -> amount rows. Velocity and Key act per note (each note its own value). */
@Composable
fun MatrixEditor(vm: SynthViewModel, modifier: Modifier = Modifier) {
    Column(
        modifier
            .fillMaxWidth()
            .background(SynthColors.Surface, RoundedCornerShape(12.dp))
            .padding(10.dp),
        verticalArrangement = Arrangement.spacedBy(4.dp),
    ) {
        Text(
            "Velocity and Key act per note — e.g. Velocity → Morph X sends hard-hit notes towards B.",
            color = SynthColors.TextDim,
            fontSize = 12.sp,
        )
        Column(
            Modifier
                .fillMaxWidth()
                .weight(1f)
                .verticalScroll(rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(2.dp),
        ) {
            vm.modRoutes.forEachIndexed { index, route ->
                RouteRow(vm, route, onChange = { vm.setRoute(index, it) }, onRemove = { vm.removeRoute(index) })
            }
            if (vm.modRoutes.size < Matrix.ROWS) {
                Text(
                    "+ Add route",
                    color = SynthColors.Accent,
                    fontSize = 14.sp,
                    fontWeight = FontWeight.SemiBold,
                    modifier = Modifier
                        .clickable { vm.addRoute() }
                        .padding(vertical = 8.dp, horizontal = 4.dp),
                )
            }
        }
    }
}

@Composable
private fun RouteRow(vm: SynthViewModel, route: ModRoute, onChange: (ModRoute) -> Unit, onRemove: () -> Unit) {
    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
        Picker(
            label = Matrix.sources[route.source],
            width = 104,
            items = Matrix.sources.mapIndexed { i, s -> i to s },
            onPick = { onChange(route.copy(source = it)) },
        )
        Text("→", color = SynthColors.TextDim, fontSize = 16.sp)
        Picker(
            label = vm.destLabel(route.dest),
            width = 160,
            items = listOf(Matrix.MORPH_X to "Morph pad X", Matrix.MORPH_Y to "Morph pad Y") +
                vm.registry.params.filter { it.key != "voice.mode" }.map { it.id to paramLabel(it) },
            onPick = { onChange(route.copy(dest = it)) },
        )
        Slider(
            value = route.amount,
            onValueChange = { onChange(route.copy(amount = it)) },
            valueRange = -1f..1f,
            colors = SliderDefaults.colors(
                thumbColor = SynthColors.Accent,
                activeTrackColor = SynthColors.Accent,
                inactiveTrackColor = SynthColors.Track,
            ),
            modifier = Modifier.weight(1f),
        )
        Text("%+.0f%%".format(route.amount * 100f), color = SynthColors.Text, fontSize = 13.sp,
            modifier = Modifier.width(46.dp))
        Text(
            "✕",
            color = SynthColors.TextDim,
            fontSize = 18.sp,
            modifier = Modifier
                .clickable(onClick = onRemove)
                .padding(horizontal = 8.dp, vertical = 4.dp),
        )
    }
}

@Composable
private fun Picker(label: String, width: Int, items: List<Pair<Int, String>>, onPick: (Int) -> Unit) {
    var open by remember { mutableStateOf(false) }
    Box {
        Text(
            label,
            color = SynthColors.Text,
            fontSize = 13.sp,
            maxLines = 1,
            modifier = Modifier
                .width(width.dp)
                .background(SynthColors.SurfaceHigh, RoundedCornerShape(6.dp))
                .clickable { open = true }
                .padding(horizontal = 8.dp, vertical = 8.dp),
        )
        DropdownMenu(expanded = open, onDismissRequest = { open = false }) {
            items.forEach { (id, text) ->
                DropdownMenuItem(text = { Text(text) }, onClick = {
                    onPick(id)
                    open = false
                })
            }
        }
    }
}
