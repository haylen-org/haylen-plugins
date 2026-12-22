// Android library module of the Watch Companion plugin. The Android backend copies it into `plugins/watch-companion/` of the Android project that it generates for an app, whose app module depends on it. The `haylen-plugin-api` library brings the faces that the plugin speaks, and the Wearable library of Google Play services brings the Data Layer, which carries the screens, the summary and the actions between the phone and the Wear OS app of the plugin.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.watchcompanion"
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
    implementation("com.google.android.gms:play-services-wearable:20.0.1")
}
