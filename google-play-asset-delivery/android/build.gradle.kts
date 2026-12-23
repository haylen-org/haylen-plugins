// Android library module of the Google Play Asset Delivery plugin. The Android backend copies it into `plugins/google-play-asset-delivery/` of the Android project that it generates for an app, whose app module depends on it. The `haylen-plugin-api` library brings the faces that the plugin speaks.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.googleplayassetdelivery"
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
    implementation("com.google.android.play:asset-delivery:2.3.0")
    // The library of Play brings an older WorkManager, whose database the shrinking of a release build removes, so the module takes the current one.
    implementation("androidx.work:work-runtime:2.12.0")
}
