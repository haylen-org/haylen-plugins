// Android library module of the Audio Player plugin. The Android backend copies it into `plugins/audio-player/` of the Android project that it generates for an app, whose app module depends on it. The `haylen-plugin-api` library brings the faces that the plugin speaks, and Media3 brings the player, its cache and the media library session.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.audioplayer"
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
    implementation("androidx.media3:media3-exoplayer:1.11.2")
    implementation("androidx.media3:media3-session:1.11.2")
    implementation("androidx.media3:media3-datasource:1.11.2")
    implementation("androidx.media3:media3-database:1.11.2")
}
