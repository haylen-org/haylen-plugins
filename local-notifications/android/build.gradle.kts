// Android library module of the Local Notifications plugin. The Android backend copies it into `plugins/local-notifications/` of the Android project that it generates for an app, whose app module depends on it. The `haylen-plugin-api` library brings the faces that the plugin speaks, and the `haylen-links` library the activity that receives the taps on its notifications.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.localnotifications"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }

    defaultConfig {
        minSdk = 27
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

// The Android project of the app gives every module the engine version it builds with.
val haylenEngineVersion = extra["haylenEngineVersion"] as String

dependencies {
    implementation("dev.haylen:haylen-plugin-api:$haylenEngineVersion")
    implementation("dev.haylen:haylen-links:$haylenEngineVersion")
}
