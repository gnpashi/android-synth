package dev.morphwave.synth.midi

import android.content.Context
import android.media.midi.MidiDevice
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiManager
import android.os.Handler
import android.os.Looper
import android.util.Log
import dev.morphwave.synth.engine.NativeEngine
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

sealed interface MidiStatus {
    data object Unavailable : MidiStatus
    data object NoDevice : MidiStatus
    data class Connecting(val name: String) : MidiStatus
    data class Connected(val name: String, val usb: Boolean) : MidiStatus
    data class Failed(val name: String, val reason: String) : MidiStatus
}

/**
 * Watches for MIDI devices (USB-OTG keyboards first) and hands the first suitable one to the
 * native engine. The JVM only does discovery; MIDI bytes are read natively via AMidi.
 */
@Suppress("DEPRECATION") // getDevices / registerDeviceCallback(cb, handler) are fine on API 29+
class MidiDeviceMonitor(context: Context) {

    private val midiManager = context.getSystemService(Context.MIDI_SERVICE) as MidiManager?
    private val handler = Handler(Looper.getMainLooper())

    private val _status = MutableStateFlow<MidiStatus>(
        if (midiManager == null) MidiStatus.Unavailable else MidiStatus.NoDevice
    )
    val status: StateFlow<MidiStatus> = _status.asStateFlow()

    private var openDevice: MidiDevice? = null
    private var openInfo: MidiDeviceInfo? = null
    private var pendingId: Int? = null

    private val callback = object : MidiManager.DeviceCallback() {
        override fun onDeviceAdded(info: MidiDeviceInfo) {
            Log.i(TAG, "Device added: ${info.displayName()} (outputs=${info.outputPortCount})")
            if (info.outputPortCount == 0 || pendingId != null) return
            val current = openInfo
            // Prefer a USB keyboard over anything else that happened to be open.
            if (current == null || (info.isUsb() && !current.isUsb())) {
                closeCurrent()
                tryOpen(info)
            }
        }

        override fun onDeviceRemoved(info: MidiDeviceInfo) {
            Log.i(TAG, "Device removed: ${info.displayName()}")
            if (info.id == openInfo?.id) {
                closeCurrent()
                scan()
            }
        }
    }

    fun start() {
        val mm = midiManager ?: return
        mm.registerDeviceCallback(callback, handler)
        scan()
    }

    fun stop() {
        midiManager?.unregisterDeviceCallback(callback)
        closeCurrent()
    }

    /** Re-scan manually (e.g. from a "retry" tap). */
    fun rescan() {
        if (openDevice == null && pendingId == null) scan()
    }

    private fun scan() {
        val mm = midiManager ?: return
        val candidate = mm.devices
            .filter { it.outputPortCount > 0 }
            .sortedBy { if (it.isUsb()) 0 else 1 }
            .firstOrNull()
        if (candidate == null) {
            _status.value = MidiStatus.NoDevice
        } else {
            tryOpen(candidate)
        }
    }

    private fun tryOpen(info: MidiDeviceInfo) {
        val mm = midiManager ?: return
        val name = info.displayName()
        pendingId = info.id
        _status.value = MidiStatus.Connecting(name)
        mm.openDevice(info, { device: MidiDevice? ->
            pendingId = null
            if (device == null) {
                _status.value = MidiStatus.Failed(name, "could not open device")
                return@openDevice
            }
            // Port 0 is the main output on virtually every keyboard.
            if (!NativeEngine.nativeOpenMidi(device, 0)) {
                device.close()
                _status.value = MidiStatus.Failed(name, "could not open MIDI port")
                return@openDevice
            }
            openDevice = device
            openInfo = info
            _status.value = MidiStatus.Connected(name, info.isUsb())
        }, handler)
    }

    private fun closeCurrent() {
        if (openDevice != null) {
            NativeEngine.nativeCloseMidi()
            runCatching { openDevice?.close() }
        }
        openDevice = null
        openInfo = null
        _status.value = if (midiManager == null) MidiStatus.Unavailable else MidiStatus.NoDevice
    }

    private fun MidiDeviceInfo.isUsb() = type == MidiDeviceInfo.TYPE_USB

    private fun MidiDeviceInfo.displayName(): String {
        val p = properties
        return p.getString(MidiDeviceInfo.PROPERTY_NAME)
            ?: p.getString(MidiDeviceInfo.PROPERTY_PRODUCT)
            ?: "MIDI device"
    }

    private companion object {
        const val TAG = "MorphwaveMidi"
    }
}
