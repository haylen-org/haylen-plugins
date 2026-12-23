// Android library module of the Car Display plugin. The Android backend copies it into `plugins/car-display/` of the Android project that it generates, whose app module depends on it. The `haylen-plugin-api` library brings the faces that the plugin speaks, the Car App Library of AndroidX brings the templates and the map surface of Android Auto and Android Automotive OS, and the car library of Android Automotive OS, which only cars hold, tells whether the car drives.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.cardisplay"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }

    // The car library of Android Automotive OS, which the app reads only on a car, through the "uses-library" of the manifest that a phone does not require.
    useLibrary("android.car")

    defaultConfig {
        // The activity of the Car App Library that shows the car display on Android Automotive OS runs from Android 10.
        minSdk = 29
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
    implementation("androidx.car.app:app:1.8.0")
    implementation("androidx.car.app:app-automotive:1.8.0")
}
