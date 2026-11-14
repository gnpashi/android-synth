package dev.morphwave.synth.sensors

import android.content.Context
import android.hardware.Sensor
import android.hardware.SensorEvent
import android.hardware.SensorEventListener
import android.hardware.SensorManager
import android.hardware.display.DisplayManager
import android.view.Display
import android.view.Surface
import kotlin.math.atan2
import kotlin.math.sqrt

/**
 * Reports how far the phone has been tilted since it was enabled (or recentred), in radians:
 *   roll  > 0 = right edge down,  pitch > 0 = top edge tilted away from you.
 * Uses the fused gravity sensor (no gyro drift), works lying flat or standing on a music stand.
 */
class TiltController(context: Context, private val onTilt: (roll: Float, pitch: Float) -> Unit) :
    SensorEventListener {

    private val sensors = context.getSystemService(Context.SENSOR_SERVICE) as SensorManager
    private val sensor: Sensor? =
        sensors.getDefaultSensor(Sensor.TYPE_GRAVITY) ?: sensors.getDefaultSensor(Sensor.TYPE_ACCELEROMETER)
    private val display: Display? =
        (context.getSystemService(Context.DISPLAY_SERVICE) as DisplayManager).getDisplay(Display.DEFAULT_DISPLAY)

    val available: Boolean get() = sensor != null

    private var running = false
    private var baseRoll = Float.NaN
    private var basePitch = 0f
    private var roll = 0f
    private var pitch = 0f

    fun start() {
        if (running || sensor == null) return
        baseRoll = Float.NaN  // recalibrate on the first reading
        running = sensors.registerListener(this, sensor, SensorManager.SENSOR_DELAY_GAME)
    }

    fun stop() {
        if (!running) return
        sensors.unregisterListener(this)
        running = false
    }

    override fun onSensorChanged(event: SensorEvent) {
        // Device axes -> screen axes for the current rotation.
        val (sx, sy) = when (display?.rotation ?: Surface.ROTATION_90) {
            Surface.ROTATION_90 -> -event.values[1] to event.values[0]
            Surface.ROTATION_180 -> -event.values[0] to -event.values[1]
            Surface.ROTATION_270 -> event.values[1] to -event.values[0]
            else -> event.values[0] to event.values[1]
        }
        val sz = event.values[2]
        val r = atan2(sx, sqrt(sy * sy + sz * sz))
        val p = atan2(sy, sz)
        if (baseRoll.isNaN()) {
            baseRoll = r
            basePitch = p
            roll = 0f
            pitch = 0f
        }
        // Light smoothing against hand jitter (~60 ms at 50 Hz).
        roll += (-(r - baseRoll) - roll) * 0.3f
        pitch += (-(p - basePitch) - pitch) * 0.3f
        onTilt(roll, pitch)
    }

    override fun onAccuracyChanged(sensor: Sensor?, accuracy: Int) = Unit
}
