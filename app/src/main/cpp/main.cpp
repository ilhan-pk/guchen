// GUCHEN - Android entry point (NativeActivity + android_native_app_glue).
#include "audio.h"
#include "game.h"
#include "renderer.h"

#include <android/log.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>
#include <android/input.h>
#include <android/keycodes.h>
#include <android/window.h>
#include <jni.h>

#include <time.h>

#include <string>

#define GUCHEN_LOG_TAG "Guchen"
#define ALOGI(...) __android_log_print(ANDROID_LOG_INFO, GUCHEN_LOG_TAG, __VA_ARGS__)
#define ALOGW(...) __android_log_print(ANDROID_LOG_WARN, GUCHEN_LOG_TAG, __VA_ARGS__)
#define ALOGE(...) __android_log_print(ANDROID_LOG_ERROR, GUCHEN_LOG_TAG, __VA_ARGS__)

namespace {

struct Engine {
    guchen::Game game;
    guchen::Renderer renderer;
    guchen::Audio audio;
    bool gameConfigured = false;
    bool audioInitialized = false;
    bool focused = true;
    double lastTime = 0.0;
};

double nowSeconds() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<double>(ts.tv_sec) + static_cast<double>(ts.tv_nsec) * 1e-9;
}

// Hides the navigation bar as best we can. Uses the classic systemUiVisibility flags, which are
// still honoured on modern Android and do not require AndroidX. Failures are non-fatal.
void applyImmersiveMode(android_app* app) {
    if (!app || !app->activity) return;
    ANativeActivity_setWindowFlags(app->activity,
                                   AWINDOW_FLAG_FULLSCREEN | AWINDOW_FLAG_KEEP_SCREEN_ON, 0);
    JNIEnv* env = nullptr;
    JavaVM* vm = app->activity->vm;
    if (!vm) return;
    bool attached = false;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
        if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK) return;
        attached = true;
    }
    if (env && app->activity->clazz) {
        jclass activityClass = env->GetObjectClass(app->activity->clazz);
        if (activityClass) {
            // Belt-and-braces landscape lock: matches android:screenOrientation="sensorLandscape"
            // in the manifest. ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE == 6.
            jmethodID setOrientation = env->GetMethodID(activityClass, "setRequestedOrientation", "(I)V");
            if (setOrientation) {
                env->CallVoidMethod(app->activity->clazz, setOrientation, 6);
            }
            if (env->ExceptionCheck()) env->ExceptionClear();
            jmethodID getWindow = env->GetMethodID(activityClass, "getWindow", "()Landroid/view/Window;");
            if (getWindow) {
                jobject window = env->CallObjectMethod(app->activity->clazz, getWindow);
                if (window) {
                    jclass windowClass = env->GetObjectClass(window);
                    jmethodID getDecorView = windowClass
                        ? env->GetMethodID(windowClass, "getDecorView", "()Landroid/view/View;") : nullptr;
                    jobject decor = getDecorView ? env->CallObjectMethod(window, getDecorView) : nullptr;
                    if (decor) {
                        jclass viewClass = env->GetObjectClass(decor);
                        jmethodID setVis = viewClass
                            ? env->GetMethodID(viewClass, "setSystemUiVisibility", "(I)V") : nullptr;
                        if (setVis) {
                            const jint flags = 0x0002 | 0x0004 | 0x0100 | 0x0200 | 0x0400 | 0x1000;
                            env->CallVoidMethod(decor, setVis, flags);
                        }
                        if (env->ExceptionCheck()) env->ExceptionClear();
                        if (viewClass) env->DeleteLocalRef(viewClass);
                        env->DeleteLocalRef(decor);
                    }
                    if (windowClass) env->DeleteLocalRef(windowClass);
                    env->DeleteLocalRef(window);
                }
            }
            env->DeleteLocalRef(activityClass);
        }
        if (env->ExceptionCheck()) env->ExceptionClear();
    }
    if (attached) vm->DetachCurrentThread();
}

void pauseAudioFocus(Engine& e, bool hasFocus) {
    e.focused = hasFocus;
    if (!hasFocus) e.game.pauseBySystem();
    e.lastTime = nowSeconds();
}

void handleAppCmd(android_app* app, int32_t cmd) {
    Engine* e = static_cast<Engine*>(app->userData);
    if (!e) return;
    switch (cmd) {
        case APP_CMD_INIT_WINDOW: {
            if (!app->window) break;
            if (!e->renderer.ready()) {
                const bool ok = e->renderer.initialize(app->window);
                ALOGI("renderer initialize: %s (gpu=%s lowEnd=%d)", ok ? "ok" : "FAILED",
                      e->renderer.deviceName(), e->renderer.lowEndDevice() ? 1 : 0);
                if (!ok) break;
                if (!e->gameConfigured) {
                    std::string settingsPath;
                    if (app->activity && app->activity->internalDataPath) {
                        settingsPath = std::string(app->activity->internalDataPath) + "/settings.txt";
                    }
                    e->game.configure(e->renderer.lowEndDevice(), settingsPath);
                    e->gameConfigured = true;
                }
                e->renderer.loadWorld(e->game.world());
                if (!e->audioInitialized) {
                    e->audio.init();
                    e->audioInitialized = true;
                }
                applyImmersiveMode(app);
                e->lastTime = nowSeconds();
            } else {
                e->renderer.notifyResize();
            }
            break;
        }
        case APP_CMD_TERM_WINDOW: {
            e->audio.shutdown();
            e->audioInitialized = false;
            e->renderer.shutdown();
            break;
        }
        case APP_CMD_WINDOW_RESIZED:
        case APP_CMD_CONFIG_CHANGED:
        case APP_CMD_CONTENT_RECT_CHANGED:
            e->renderer.notifyResize();
            break;
        case APP_CMD_GAINED_FOCUS:
            pauseAudioFocus(*e, true);
            break;
        case APP_CMD_LOST_FOCUS:
            pauseAudioFocus(*e, false);
            break;
        case APP_CMD_PAUSE:
            e->game.pauseBySystem();
            break;
        case APP_CMD_DESTROY:
            e->audio.shutdown();
            e->audioInitialized = false;
            e->renderer.shutdown();
            break;
        default:
            break;
    }
}

bool mapKeyCode(int32_t kc, guchen::GameKey& out) {
    switch (kc) {
        case AKEYCODE_W: out = guchen::KEY_W; return true;
        case AKEYCODE_A: out = guchen::KEY_A; return true;
        case AKEYCODE_S: out = guchen::KEY_S; return true;
        case AKEYCODE_D: out = guchen::KEY_D; return true;
        case AKEYCODE_DPAD_UP: out = guchen::KEY_UP; return true;
        case AKEYCODE_DPAD_DOWN: out = guchen::KEY_DOWN; return true;
        case AKEYCODE_DPAD_LEFT: out = guchen::KEY_LEFT; return true;
        case AKEYCODE_DPAD_RIGHT: out = guchen::KEY_RIGHT; return true;
        case AKEYCODE_SPACE: out = guchen::KEY_SPACE; return true;
        case AKEYCODE_ENTER:
        case AKEYCODE_DPAD_CENTER:
        case AKEYCODE_NUMPAD_ENTER: out = guchen::KEY_ENTER; return true;
        case AKEYCODE_ESCAPE: out = guchen::KEY_ESCAPE; return true;
        case AKEYCODE_P: out = guchen::KEY_P; return true;
        case AKEYCODE_BACK: out = guchen::KEY_BACK; return true;
        default: return false;
    }
}

int32_t handleInput(android_app* app, AInputEvent* event) {
    Engine* e = static_cast<Engine*>(app->userData);
    if (!e || !e->gameConfigured) return 0;
    const int32_t type = AInputEvent_getType(event);
    if (type == AINPUT_EVENT_TYPE_MOTION) {
        const int32_t action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
        const size_t idx = static_cast<size_t>(AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
                           AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
        const int32_t pointerId = AMotionEvent_getPointerId(event, idx);
        const float x = AMotionEvent_getX(event, idx);
        const float y = AMotionEvent_getY(event, idx);
        switch (action) {
            case AMOTION_EVENT_ACTION_DOWN:
            case AMOTION_EVENT_ACTION_POINTER_DOWN:
                e->game.touchDown(pointerId, x, y);
                e->lastTime = nowSeconds();
                break;
            case AMOTION_EVENT_ACTION_MOVE: {
                const size_t count = AMotionEvent_getPointerCount(event);
                for (size_t i = 0; i < count; ++i) {
                    e->game.touchMove(AMotionEvent_getPointerId(event, i),
                                      AMotionEvent_getX(event, i), AMotionEvent_getY(event, i));
                }
                break;
            }
            case AMOTION_EVENT_ACTION_UP:
            case AMOTION_EVENT_ACTION_POINTER_UP:
                e->game.touchUp(pointerId, x, y);
                break;
            case AMOTION_EVENT_ACTION_CANCEL:
                e->game.touchCancel();
                break;
            default:
                break;
        }
        return 1;
    }
    if (type == AINPUT_EVENT_TYPE_KEY) {
        const int32_t kc = AKeyEvent_getKeyCode(event);
        const int32_t action = AKeyEvent_getAction(event);
        guchen::GameKey key;
        if (!mapKeyCode(kc, key)) return 0;
        if (key == guchen::KEY_BACK) {
            if (action == AKEY_EVENT_ACTION_UP) {
                const bool consumed = e->game.onBack();
                return consumed ? 1 : 0;
            }
            return 1;
        }
        if (action == AKEY_EVENT_ACTION_DOWN) {
            e->game.keyDown(key);
            e->lastTime = nowSeconds();
        } else if (action == AKEY_EVENT_ACTION_UP) {
            e->game.keyUp(key);
        }
        return 1;
    }
    return 0;
}

}  // namespace

void android_main(android_app* app) {
    Engine engine;
    app->userData = &engine;
    app->onAppCmd = handleAppCmd;
    app->onInputEvent = handleInput;
    engine.lastTime = nowSeconds();

    bool running = true;
    while (running) {
        int events = 0;
        android_poll_source* source = nullptr;
        const int timeoutMs = engine.renderer.ready() ? 0 : 24;
        while (ALooper_pollOnce(timeoutMs, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
            if (source) source->process(app, source);
            if (app->destroyRequested) {
                running = false;
                break;
            }
        }
        if (!running) break;

        const double now = nowSeconds();
        float dt = static_cast<float>(now - engine.lastTime);
        engine.lastTime = now;
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.1f) dt = 0.1f;

        if (engine.gameConfigured) {
            if (engine.focused) engine.game.update(dt);
            engine.audio.update(engine.game);
            if (engine.renderer.ready()) {
                if (!engine.renderer.render(engine.game)) {
                    struct timespec ts{0, 8 * 1000 * 1000};
                    nanosleep(&ts, nullptr);
                }
            } else {
                struct timespec ts{0, 8 * 1000 * 1000};
                nanosleep(&ts, nullptr);
            }
        } else {
            struct timespec ts{0, 16 * 1000 * 1000};
            nanosleep(&ts, nullptr);
        }
    }

    engine.audio.shutdown();
    engine.renderer.shutdown();
    ALOGI("GUCHEN main loop exited");
}
