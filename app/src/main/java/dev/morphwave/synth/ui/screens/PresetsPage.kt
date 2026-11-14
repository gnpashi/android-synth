package dev.morphwave.synth.ui.screens

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.platform.LocalFocusManager
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import dev.morphwave.synth.SynthViewModel
import dev.morphwave.synth.ui.SynthColors

/** Save / load / delete full patches (sound, 4 morph corners, macros, holds). */
@Composable
fun PresetsPage(vm: SynthViewModel) {
    var name by remember { mutableStateOf(vm.currentPreset ?: "") }
    var confirmDelete by remember { mutableStateOf<String?>(null) }
    var confirmOverwrite by remember { mutableStateOf(false) }
    var message by remember { mutableStateOf<String?>(null) }
    val focus = LocalFocusManager.current

    fun save() {
        if (vm.presetExists(name) && !confirmOverwrite && name != vm.currentPreset) {
            confirmOverwrite = true
            message = "\"$name\" exists — tap Save again to overwrite"
            return
        }
        message = if (vm.savePreset(name)) "Saved \"${vm.currentPreset}\"" else "Enter a name first"
        confirmOverwrite = false
        focus.clearFocus()
    }

    Row(Modifier.fillMaxSize(), horizontalArrangement = Arrangement.spacedBy(16.dp)) {
        // ---- list
        Column(
            Modifier
                .weight(1f)
                .fillMaxHeight()
                .background(SynthColors.Surface, RoundedCornerShape(12.dp))
                .padding(10.dp),
            verticalArrangement = Arrangement.spacedBy(6.dp),
        ) {
            Text("PRESETS", color = SynthColors.Accent, fontSize = 11.sp, fontWeight = FontWeight.Bold,
                letterSpacing = 1.5.sp)
            LazyColumn(verticalArrangement = Arrangement.spacedBy(4.dp)) {
                item {
                    PresetRow(
                        name = "Factory: Morphwave Init",
                        selected = vm.currentPreset == null,
                        onLoad = {
                            vm.loadFactory()
                            name = ""
                            message = "Loaded factory patch"
                        },
                        onDelete = null,
                        deleteArmed = false,
                    )
                }
                items(vm.presetNames, key = { it }) { preset ->
                    PresetRow(
                        name = preset,
                        selected = vm.currentPreset == preset,
                        onLoad = {
                            vm.loadPreset(preset)
                            name = preset
                            confirmDelete = null
                            message = "Loaded \"$preset\""
                        },
                        onDelete = {
                            if (confirmDelete == preset) {
                                vm.deletePreset(preset)
                                confirmDelete = null
                                message = "Deleted \"$preset\""
                            } else {
                                confirmDelete = preset
                            }
                        },
                        deleteArmed = confirmDelete == preset,
                    )
                }
            }
            if (vm.presetNames.isEmpty()) {
                Text("No saved presets yet — name the current sound on the right and save it.",
                    color = SynthColors.TextDim, fontSize = 13.sp)
            }
        }

        // ---- save panel
        Column(
            Modifier
                .weight(0.8f)
                .fillMaxHeight()
                .background(SynthColors.Surface, RoundedCornerShape(12.dp))
                .verticalScroll(rememberScrollState())
                .padding(14.dp),
            verticalArrangement = Arrangement.spacedBy(10.dp),
        ) {
            Text("SAVE CURRENT SOUND", color = SynthColors.Accent, fontSize = 11.sp, fontWeight = FontWeight.Bold,
                letterSpacing = 1.5.sp)
            Text("All 4 corners, macros, holds, pad position", color = SynthColors.TextDim, fontSize = 12.sp)
            BasicTextField(
                value = name,
                onValueChange = {
                    name = it.take(40)
                    confirmOverwrite = false
                },
                singleLine = true,
                textStyle = TextStyle(color = SynthColors.Text, fontSize = 18.sp),
                cursorBrush = SolidColor(SynthColors.Accent),
                keyboardOptions = KeyboardOptions(imeAction = ImeAction.Done),
                keyboardActions = KeyboardActions(onDone = { save() }),
                modifier = Modifier
                    .fillMaxWidth()
                    .background(SynthColors.SurfaceHigh, RoundedCornerShape(8.dp))
                    .padding(horizontal = 12.dp, vertical = 10.dp),
                decorationBox = { inner ->
                    if (name.isEmpty()) Text("Preset name", color = SynthColors.TextDim, fontSize = 18.sp)
                    inner()
                },
            )
            Text(
                if (confirmOverwrite) "Overwrite" else "Save",
                color = SynthColors.Background,
                fontSize = 17.sp,
                fontWeight = FontWeight.Bold,
                modifier = Modifier
                    .background(if (confirmOverwrite) SynthColors.Warn else SynthColors.Accent, RoundedCornerShape(10.dp))
                    .clickable { save() }
                    .padding(horizontal = 28.dp, vertical = 10.dp),
            )
            message?.let { Text(it, color = SynthColors.Text, fontSize = 14.sp) }
        }
    }
}

@Composable
private fun PresetRow(
    name: String,
    selected: Boolean,
    onLoad: () -> Unit,
    onDelete: (() -> Unit)?,
    deleteArmed: Boolean,
) {
    Row(
        Modifier
            .fillMaxWidth()
            .background(if (selected) SynthColors.SurfaceHigh else SynthColors.Background, RoundedCornerShape(8.dp))
            .border(1.dp, if (selected) SynthColors.Accent else SynthColors.Track, RoundedCornerShape(8.dp))
            .clickable(onClick = onLoad)
            .padding(start = 14.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(
            name,
            color = if (selected) SynthColors.Accent else SynthColors.Text,
            fontSize = 16.sp,
            fontWeight = if (selected) FontWeight.SemiBold else FontWeight.Normal,
            modifier = Modifier
                .weight(1f)
                .padding(vertical = 12.dp),
        )
        if (onDelete != null) {
            Text(
                if (deleteArmed) "Delete?" else "✕",
                color = if (deleteArmed) SynthColors.Bad else SynthColors.TextDim,
                fontSize = if (deleteArmed) 14.sp else 18.sp,
                fontWeight = FontWeight.SemiBold,
                modifier = Modifier
                    .clickable(onClick = onDelete)
                    .padding(horizontal = 16.dp, vertical = 12.dp),
            )
        }
    }
}
