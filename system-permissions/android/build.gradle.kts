// Android library module of the System Permissions plugin. The tooling copies it into `plugins/system-permissions/` of the Android project that it generates for an app, and every module of a plugin that lists `system-permissions` in its `dependencies` reaches its classes through `api(project(":plugins:system-permissions"))`, which the tooling writes. The `haylen-plugin-api` library brings the faces that the plugin speaks.
plugins {
    id("com.android.library")
}

android {
    namespace = "com.haylen.plugins.systempermissions"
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

    // The queue of the prompts is plain logic, which its tests check on the JVM.
    testImplementation("junit:junit:4.13.2")
}
