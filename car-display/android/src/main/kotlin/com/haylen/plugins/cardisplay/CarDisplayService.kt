package com.haylen.plugins.cardisplay

import android.content.pm.ApplicationInfo
import androidx.car.app.CarAppService
import androidx.car.app.Session
import androidx.car.app.SessionInfo
import androidx.car.app.validation.HostValidator

// The car app service that Android Auto and Android Automotive OS bind to when the driver opens the app in the car, which the plugin declares in the manifest of the app with the category of the parameter "androidCategory", and with the category of the instrument cluster when the parameter "androidCluster" is true. The car display gets the session of the templates of the app and the instrument cluster a session of the map alone. A debuggable build takes every host, such as the test host of an emulator, and a release build only the hosts that the Car App Library lists as those of Android Auto and Android Automotive OS.
class CarDisplayService : CarAppService() {
    override fun createHostValidator(): HostValidator {
        if (applicationInfo.flags and ApplicationInfo.FLAG_DEBUGGABLE != 0) {
            return HostValidator.ALLOW_ALL_HOSTS_VALIDATOR
        }

        return HostValidator.Builder(applicationContext).addAllowedHosts(androidx.car.app.R.array.hosts_allowlist_sample).build()
    }

    override fun onCreateSession(sessionInfo: SessionInfo): Session {
        if (sessionInfo.displayType == SessionInfo.DISPLAY_TYPE_CLUSTER) {
            return CarDisplayClusterSession()
        }

        return CarDisplaySession()
    }
}
