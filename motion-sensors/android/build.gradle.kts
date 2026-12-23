// Android library module of the Motion Sensors plugin. The Android backend copies it into `plugins/motion-sensors/` of the Android project that it generates for an app, whose app module depends on it. The `haylen-plugin-api` library brings the faces that the plugin speaks.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.motionsensors"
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
}
