package com.jacksonworld.riverlights.spatial.platform

import android.content.Intent
import android.util.Log
import android.view.KeyEvent
import android.view.MotionEvent
import androidx.compose.runtime.*
import com.jacksonworld.riverlights.spatial.Travel
import com.pico.spatial.ui.platform.stub.SpatialLaunchActivity
import kotlin.math.abs

class LaunchActivity : SpatialLaunchActivity() {
    private val app get() = application as SpatialApplication
    var book by mutableStateOf<com.jacksonworld.riverlights.spatial.Journal?>(null)
        private set
    var selected by mutableIntStateOf(7)
        private set
    var help by mutableStateOf(false)
    var departing by mutableStateOf(false)
        private set
    var failed by mutableStateOf(false)
        private set
    private var latched = false

    override fun onResume() {
        super.onResume()
        val updated = Travel.load(this)
        if (book == null || departing) selected = updated.current
        book = updated
        departing = false
        latched = false
        app.host = this
        Log.i("RiverSpatial", "JOURNAL ready region=${updated.current} restored=${updated.restored} jobs=${updated.jobs} seals=${updated.seals}")
    }

    override fun onDestroy() {
        if (app.host === this) app.host = null
        super.onDestroy()
    }

    fun select(index: Int) {
        if (departing || index !in 0..19) return
        selected = index
        failed = false
        Log.i("RiverSpatial", "SELECT region=$index")
    }

    fun enter() {
        if (departing || isFinishing || isDestroyed || app.host !== this) return
        departing = true
        failed = false
        help = false
        Log.i("RiverSpatial", "DEPART region=$selected")
        try {
            startActivity(Intent(this, GameActivity::class.java)
                .addCategory("org.khronos.openxr.intent.category.IMMERSIVE_HMD")
                .putExtra("region", selected))
        } catch (e: RuntimeException) {
            Log.e("RiverSpatial", "Launch failed", e)
            failed = true
            departing = false
        }
    }

    private fun move(dx: Int, dy: Int) {
        if (help) return
        val col = (selected % 5 + dx).coerceIn(0, 4)
        val row = (selected / 5 + dy).coerceIn(0, 3)
        select(row * 5 + col)
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0 && !departing) {
            when (event.keyCode) {
                KeyEvent.KEYCODE_DPAD_LEFT -> move(-1, 0)
                KeyEvent.KEYCODE_DPAD_RIGHT -> move(1, 0)
                KeyEvent.KEYCODE_DPAD_UP -> move(0, -1)
                KeyEvent.KEYCODE_DPAD_DOWN -> move(0, 1)
                KeyEvent.KEYCODE_BUTTON_X -> help = !help
                KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_DPAD_CENTER -> enter()
                else -> return super.dispatchKeyEvent(event)
            }
            return true
        }
        return super.dispatchKeyEvent(event)
    }

    override fun dispatchGenericMotionEvent(event: MotionEvent): Boolean {
        if (event.isFromSource(android.view.InputDevice.SOURCE_JOYSTICK) && !departing) {
            val x = event.getAxisValue(MotionEvent.AXIS_X)
            val y = event.getAxisValue(MotionEvent.AXIS_Y)
            val peak = maxOf(abs(x), abs(y))
            if (peak < .3f) latched = false
            if (peak > .65f && !latched) {
                if (abs(x) > abs(y)) move(if (x > 0) 1 else -1, 0)
                else move(0, if (y > 0) 1 else -1)
                latched = true
            }
            return true
        }
        return super.dispatchGenericMotionEvent(event)
    }
}
