// The Wear OS app of the Watch Companion plugin, a module of its own that the Android backend copies into `companions/Watch/` of the Android project of an app and builds next to the app, with the application id, the version and the signing keys of the app, which the backend adds to this file. It shows the screens that the Lua of the phone describes with Compose for Wear OS, the summary in a tile and in the complications of the watch face, and talks to the phone through the Data Layer of Google Play services.
plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.plugin.compose")
}

android {
    namespace = "com.haylen.plugins.watchcompanion.wear"
    compileSdk {
        version = release(37) {
            minorApiLevel = 2
        }
    }

    defaultConfig {
        // Wear OS 3, the oldest system of the watches that Google Play offers apps to.
        minSdk = 30
        targetSdk = 37
    }

    buildFeatures {
        compose = true
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

dependencies {
    implementation("androidx.activity:activity-compose:1.13.1")
    implementation("androidx.wear.compose:compose-material3:1.7.2")
    implementation("androidx.wear.compose:compose-navigation:1.7.2")
    implementation("androidx.wear.tiles:tiles:1.6.2")
    implementation("androidx.wear.protolayout:protolayout-material3:1.4.2")
    implementation("androidx.wear.watchface:watchface-complications-data-source:1.3.0")
    implementation("androidx.concurrent:concurrent-futures:1.3.0")
    implementation("com.google.android.gms:play-services-wearable:20.0.1")
}
