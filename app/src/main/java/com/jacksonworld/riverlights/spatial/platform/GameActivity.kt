package com.jacksonworld.riverlights.spatial.platform

import android.app.NativeActivity

class GameActivity : NativeActivity() {
    fun landingZone(): Int = intent.getIntExtra("region", -1)
}
