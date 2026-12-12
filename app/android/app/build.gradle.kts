// Empaqueta el motor (libmain.so + SDL2 + OpenAL) y las pantallas en Java (MenuActivity, GameActivity).
plugins {
    id("com.android.application")
}

android {
    namespace = "com.gtasapc.recomp"
    compileSdk = 34

    defaultConfig {
        applicationId = "com.gtasapc.recomp"
        minSdk = 30
        targetSdk = 34
        versionCode = 1
        versionName = "0.1.0"
        ndk { abiFilters += "arm64-v8a" }
    }

    buildTypes {
        release { isMinifyEnabled = false }
    }
}
