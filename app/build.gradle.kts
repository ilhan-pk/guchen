plugins {
    id("com.android.application")
}

base {
    archivesName.set("guchen")
}

android {
    namespace = "com.guchen.game"
    compileSdk = 35
    ndkVersion = "27.2.12479018"

    defaultConfig {
        applicationId = "com.guchen.game"
        minSdk = 24
        targetSdk = 35
        versionCode = 1
        versionName = "1.0.0"

        ndk {
            abiFilters += listOf("arm64-v8a", "armeabi-v7a")
        }

        externalNativeBuild {
            cmake {
                arguments += listOf("-DANDROID_STL=c++_static")
                cppFlags += listOf("-std=c++17")
                val shaderCompiler = (project.findProperty("GUCHEN_GLSL_COMPILER") as String?)
                    ?.takeIf { it.isNotBlank() }
                if (shaderCompiler != null) {
                    arguments += "-DGUCHEN_GLSL_COMPILER=$shaderCompiler"
                }
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    val releaseKeystore: String? = System.getenv("GUCHEN_KEYSTORE")?.takeIf { it.isNotBlank() }

    signingConfigs {
        if (releaseKeystore != null) {
            create("release") {
                storeFile = file(releaseKeystore)
                storePassword = System.getenv("GUCHEN_KEYSTORE_PASSWORD")
                keyAlias = System.getenv("GUCHEN_KEY_ALIAS")
                keyPassword = System.getenv("GUCHEN_KEY_PASSWORD")
            }
        }
    }

    buildTypes {
        getByName("debug") {
            isMinifyEnabled = false
            signingConfig = signingConfigs.getByName("debug")
        }
        getByName("release") {
            isMinifyEnabled = false
            isShrinkResources = false
            signingConfig = if (releaseKeystore != null) {
                signingConfigs.getByName("release")
            } else {
                // No release keystore configured: produce an installable, debug-signed release APK.
                signingConfigs.getByName("debug")
            }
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

    buildFeatures {
        buildConfig = false
        aidl = false
        renderScript = false
        shaders = false
    }

    packaging {
        jniLibs {
            useLegacyPackaging = false
        }
        resources {
            excludes += listOf("META-INF/*.version", "META-INF/*.kotlin_module")
        }
    }
}
