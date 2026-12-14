package com.jacksonworld.riverlights.spatial.platform

import android.app.Application
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.pico.spatial.ui.foundation.dsl.launch
import com.jacksonworld.riverlights.spatial.mainApp

class SpatialApplication : Application() {
    var host by mutableStateOf<LaunchActivity?>(null)
    override fun onCreate() {
        super.onCreate()
        // Only one XR host in each process. The immersive activity owns its OpenXR lifecycle.
        if (getProcessName() == packageName) launch(::mainApp)
    }
}
