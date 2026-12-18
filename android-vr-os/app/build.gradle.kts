plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.android)
}

android {
    namespace = "com.vros.app"
    compileSdk = 35

    defaultConfig {
        applicationId = "com.vros.app"
        minSdk = 26
        targetSdk = 35
        versionCode = 2
        versionName = "0.2-cardboard"

        ndk {
            abiFilters += listOf("armeabi-v7a", "arm64-v8a")
        }

        externalNativeBuild {
            cmake {
                cppFlags += listOf("-std=c++17", "-O2")
                arguments += listOf("-DANDROID_STL=c++_shared")
            }
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            proguardFiles(
                getDefaultProguardFile("proguard-android-optimize.txt"),
                "proguard-rules.pro"
            )
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    kotlinOptions {
        jvmTarget = "17"
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    packaging {
        jniLibs {
            pickFirsts += listOf("**/libGfxPluginCardboard.so")
        }
    }
}

val verifyCardboardSdk = tasks.register("verifyCardboardSdk") {
    doLast {
        val aar = file("libs/cardboard-sdk.aar")
        val header = file("libraries/include/cardboard.h")
        if (!aar.exists() || !header.exists()) {
            throw GradleException(
                "Falta compilar el SDK oficial de Google Cardboard.\n" +
                    "Ejecutá primero: bash scripts/build_cardboard_sdk.sh (o usá el flujo automático de GitHub Actions)."
            )
        }
    }
}

tasks.named("preBuild").configure {
    dependsOn(verifyCardboardSdk)
}

dependencies {
    // SDK oficial de Google Cardboard compilado desde https://github.com/googlevr/cardboard
    implementation(files("libs/cardboard-sdk.aar"))

    // Dependencias requeridas por el SDK oficial de Cardboard (escáner QR y protobuf)
    implementation(libs.androidx.core.ktx)
    implementation(libs.androidx.appcompat)
    implementation(libs.google.material)
    implementation(libs.play.services.vision)
    implementation(libs.protobuf.javalite)
}

dependencies {
    implementation("com.google.mediapipe:tasks-vision:0.10.14")
}

dependencies {
    implementation("androidx.camera:camera-core:1.4.2")
    implementation("androidx.camera:camera-camera2:1.4.2")
    implementation("androidx.camera:camera-lifecycle:1.4.2")
    implementation("androidx.camera:camera-view:1.4.2")
}
