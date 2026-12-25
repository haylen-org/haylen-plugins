// Android library module of the Push Notifications plugin. The Android backend copies it into `plugins/push-notifications/` of the Android project that it generates for an app, whose app module depends on it. The `haylen-plugin-api` library brings the faces that the plugin speaks, `haylen-links` the activity that the taps of notifications start, and the Firebase bill of materials picks the versions of the libraries of Firebase Cloud Messaging, the push service of Android.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.pushnotifications"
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
    implementation(platform("com.google.firebase:firebase-bom:35.1.0"))
    implementation("com.google.firebase:firebase-messaging")
    implementation("com.google.firebase:firebase-installations")
}
