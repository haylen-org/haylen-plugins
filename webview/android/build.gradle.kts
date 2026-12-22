// Android library module of the Web View plugin. The Android backend copies it into `plugins/webview/` of the Android project that it generates, whose app module depends on it. The `haylen-plugin-api` library brings the faces that the plugin speaks, and the WebKit library of AndroidX brings the script that runs before the scripts of every page and the listener of the messages of the page, on the WebView of the system.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.webview"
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
    implementation("androidx.webkit:webkit:1.18.0")
}
