// Android library module of the plugin of Epic Online Services. The Android backend copies it into `plugins/epic-online-services/` of the Android project that it generates, whose app module depends on it. The `haylen-plugin-api` library brings the faces that the plugin speaks, and the Android library of the SDK of Epic Online Services, whose version with the static C++ runtime matches the runtime of the engine, comes from the folder that the environment variable `EOS_SDK_DIR` names, with the AndroidX libraries that it builds on.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.epiconlineservices"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }

    defaultConfig {
        // The SDK of Epic Online Services runs from Android 6.
        minSdk = 23
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

// The Android project of the app gives every module the engine version it builds with.
val haylenEngineVersion = extra["haylenEngineVersion"] as String

// Epic hands the SDK only to the developers that sign in to its Developer Portal, so the build takes it from their folder.
val eosSdk = System.getenv("EOS_SDK_DIR").orEmpty()
val eosLibrary = file("$eosSdk/Bin/Android/static-stdc++/aar/eossdk-StaticSTDC-release.aar")
if (eosSdk.isEmpty() || !eosLibrary.isFile) {
    throw GradleException("The plugin of Epic Online Services needs the SDK of Epic Online Services for Android. Download it from the Developer Portal of Epic at https://dev.epicgames.com/portal, unpack it and set the environment variable \"EOS_SDK_DIR\" to its folder \"SDK\", which holds \"Bin/Android/static-stdc++/aar/eossdk-StaticSTDC-release.aar\".")
}

dependencies {
    implementation("dev.haylen:haylen-plugin-api:$haylenEngineVersion")
    implementation(files(eosLibrary))
    implementation("androidx.browser:browser:1.9.0")
    implementation("androidx.constraintlayout:constraintlayout:2.2.1")
    implementation("androidx.security:security-crypto:1.1.0")
}
