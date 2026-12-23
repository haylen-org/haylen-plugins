// Android library module of the plugin of augmented reality. The Android backend copies it into `plugins/augmented-reality/` of the Android project that it generates for an app, whose app module depends on it, and gives it the module of the plugin `device-camera`, whose permission it asks for. The `haylen-plugin-api` library brings the faces that the plugin speaks, and ARCore the library that the engine part of the plugin links, so its version is the one of `engine/CMakeLists.txt`.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.augmentedreality"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }

    defaultConfig {
        minSdk = 27
        consumerProguardFiles("consumer-rules.pro")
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
    implementation("com.google.ar:core:1.58.0")
}
