#include "audio.h"

#include "game.h"
#include "math3d.h"

#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>

#include <android/log.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <thread>

#define GUCHEN_LOG_TAG "GuchenAudio"
#define ALOGI(...) __android_log_print(ANDROID_LOG_INFO, GUCHEN_LOG_TAG, __VA_ARGS__)
#define ALOGW(...) __android_log_print(ANDROID_LOG_WARN, GUCHEN_LOG_TAG, __VA_ARGS__)

namespace guchen {

namespace {
constexpr int kFrames = 512;       // ~23 ms at 22.05 kHz
constexpr int kBuffers = 4;        // ~93 ms total queue
constexpr float kRate = 22050.0f;
}  // namespace

struct Audio::Impl {
    // ---- OpenSL ES objects --------------------------------------------------------------
    SLObjectItf engineObj = nullptr;
    SLEngineItf engine = nullptr;
    SLObjectItf mixObj = nullptr;
    SLObjectItf playerObj = nullptr;
    SLPlayItf play = nullptr;
    SLAndroidSimpleBufferQueueItf queue = nullptr;

    // ---- Threading ----------------------------------------------------------------------
    std::atomic<bool> running{false};
    std::thread worker;
    std::mutex mutex;
    std::condition_variable cv;
    int freeBuffers = 0;
    int nextBuffer = 0;
    int16_t buffers[kBuffers][kFrames] = {};

    // ---- State published by the game thread ---------------------------------------------
    std::atomic<bool> enabled{true};
    std::atomic<uint32_t> pendingEvents{0};
    std::atomic<float> nightBlend{0.0f};
    std::atomic<float> titleLevel{1.0f};
    std::atomic<float> pausedLevel{0.0f};
    std::atomic<float> sanctuaryLevel{0.0f};
    std::atomic<float> lanternLevel{1.0f};

    // ---- Synth state (worker thread only) -----------------------------------------------
    struct Voice {
        int kind = 0;        // 0 bell, 1 noise, 2 glide
        float age = 0.0f;
        float dur = 0.0f;
        float f0 = 0.0f;
        float f1 = 0.0f;
        float amp = 0.0f;
        float phase = 0.0f;
        float noiseLp = 0.0f;
        int delayFrames = 0;
        bool active = false;
    };
    Voice voices[24];
    float t = 0.0f;
    uint32_t rng = 0x51ED270Bu;
    float windLp1 = 0.0f;
    float windLp2 = 0.0f;
    float chimeTimer = 2.0f;

    static void bqCallback(SLAndroidSimpleBufferQueueItf, void* context) {
        Impl* self = static_cast<Impl*>(context);
        {
            std::lock_guard<std::mutex> lk(self->mutex);
            self->freeBuffers++;
        }
        self->cv.notify_one();
    }

    Voice* allocVoice() {
        for (Voice& v : voices) {
            if (!v.active) {
                v = Voice{};
                v.active = true;
                return &v;
            }
        }
        return nullptr;
    }

    void addBell(float freq, float delay, float dur, float amp) {
        Voice* v = allocVoice();
        if (!v) return;
        v->kind = 0;
        v->f0 = freq;
        v->dur = dur;
        v->amp = amp;
        v->delayFrames = static_cast<int>(delay * kRate);
    }

    void addNoise(float delay, float dur, float amp) {
        Voice* v = allocVoice();
        if (!v) return;
        v->kind = 1;
        v->dur = dur;
        v->amp = amp;
        v->delayFrames = static_cast<int>(delay * kRate);
    }

    void addGlide(float f0, float f1, float delay, float dur, float amp) {
        Voice* v = allocVoice();
        if (!v) return;
        v->kind = 2;
        v->f0 = f0;
        v->f1 = f1;
        v->dur = dur;
        v->amp = amp;
        v->delayFrames = static_cast<int>(delay * kRate);
    }

    void triggerEvents(uint32_t ev) {
        if (ev & SND_UI) {
            addBell(1046.5f, 0.0f, 0.09f, 0.11f);
        }
        if (ev & SND_PICKUP) {
            addBell(880.0f, 0.0f, 0.22f, 0.15f);
            addBell(1318.51f, 0.07f, 0.30f, 0.13f);
        }
        if (ev & SND_LIGHT) {
            static const float notes[5] = {523.25f, 659.25f, 783.99f, 1046.5f, 1318.51f};
            for (int i = 0; i < 5; ++i) addBell(notes[i], 0.09f * static_cast<float>(i), 0.8f, 0.19f);
            addNoise(0.0f, 0.55f, 0.045f);
            addGlide(174.61f, 349.23f, 0.0f, 0.8f, 0.045f);
        }
        if (ev & SND_DUSK) {
            addGlide(164.81f, 82.41f, 0.0f, 2.4f, 0.095f);
            addBell(196.0f, 0.0f, 1.9f, 0.14f);
            addBell(293.66f, 0.35f, 1.6f, 0.09f);
            addBell(146.83f, 0.75f, 2.1f, 0.10f);
        }
        if (ev & SND_DAWN) {
            addBell(392.0f, 0.0f, 0.9f, 0.13f);
            addBell(523.25f, 0.14f, 0.9f, 0.13f);
            addBell(659.25f, 0.28f, 1.0f, 0.12f);
            addBell(783.99f, 0.42f, 1.2f, 0.10f);
            addGlide(196.0f, 392.0f, 0.0f, 1.5f, 0.045f);
        }
        if (ev & SND_HURT) {
            addNoise(0.0f, 0.35f, 0.20f);
            addGlide(170.0f, 62.0f, 0.0f, 0.32f, 0.18f);
            addBell(311.13f, 0.0f, 0.45f, 0.11f);
            addBell(329.63f, 0.0f, 0.45f, 0.09f);
        }
        if (ev & SND_WIN) {
            static const float notes[6] = {523.25f, 659.25f, 783.99f, 1046.5f, 1318.51f, 1567.98f};
            for (int i = 0; i < 6; ++i) addBell(notes[i], 0.15f * static_cast<float>(i), 2.3f, 0.19f);
            addBell(261.63f, 0.20f, 3.0f, 0.11f);
            addBell(392.0f, 0.30f, 3.0f, 0.11f);
            addBell(523.25f, 0.40f, 3.0f, 0.11f);
            addGlide(130.81f, 261.63f, 0.0f, 2.6f, 0.065f);
        }
        if (ev & SND_DEATH) {
            addGlide(246.94f, 49.0f, 0.0f, 2.6f, 0.17f);
            addNoise(0.0f, 0.8f, 0.10f);
            addBell(220.0f, 0.0f, 2.4f, 0.12f);
            addBell(146.83f, 0.3f, 2.6f, 0.12f);
        }
    }

    void synthBuffer(int16_t* out) {
        triggerEvents(pendingEvents.exchange(0));
        const bool en = enabled.load();
        const float night = nightBlend.load();
        const float titleM = titleLevel.load();
        const float paused = pausedLevel.load();
        const float sanctuary = sanctuaryLevel.load();
        const float lantern = lanternLevel.load();
        const float dayM = (1.0f - night) * (1.0f - paused * 0.55f);
        const float nightM = night * (1.0f - paused * 0.55f);
        const float dt = 1.0f / kRate;

        for (int i = 0; i < kFrames; ++i) {
            rng ^= rng << 13;
            rng ^= rng >> 17;
            rng ^= rng << 5;
            const float white = static_cast<float>(static_cast<int32_t>(rng)) / 2147483648.0f;
            windLp1 += (white - windLp1) * 0.045f;
            windLp2 += (windLp1 - windLp2) * 0.060f;

            // Soft title chimes, sparse and pentatonic.
            if (titleM > 0.5f) {
                chimeTimer -= dt;
                if (chimeTimer <= 0.0f) {
                    static const float notes[7] = {392.0f, 523.25f, 587.33f, 659.25f, 783.99f, 880.0f, 1046.5f};
                    const uint32_t pick = (rng >> 9) % 7u;
                    addBell(notes[pick], 0.0f, 2.4f, 0.050f);
                    chimeTimer = 3.0f + static_cast<float>((rng >> 16) & 255u) / 255.0f * 3.6f;
                }
            } else {
                chimeTimer = 1.4f;
            }

            float mix = 0.0f;
            // Wind bed.
            const float windLfo = 0.72f + 0.28f * std::sin(t * 0.17f);
            mix += windLp2 * 0.32f * windLfo;

            // Day pad: open fifth with slow breathing.
            mix += dayM * (0.032f * std::sin(kTau * 110.0f * t) * (0.80f + 0.20f * std::sin(t * 0.21f)) +
                           0.021f * std::sin(kTau * 164.81f * t + 0.4f) * (0.75f + 0.25f * std::sin(t * 0.13f)) +
                           0.011f * std::sin(kTau * 220.0f * t + 1.1f) * (0.60f + 0.40f * std::sin(t * 0.09f)));

            // Night: deep, patient drone with a far-off glassy shimmer.
            mix += nightM * (0.048f * std::sin(kTau * 55.0f * t) +
                             0.030f * std::sin(kTau * 82.41f * t + 0.7f) * (0.80f + 0.20f * std::sin(t * 0.11f)) +
                             0.016f * std::sin(kTau * 110.30f * t + 2.0f) * (0.60f + 0.40f * std::sin(t * 0.07f)) +
                             0.007f * std::sin(kTau * 659.25f * t + 0.5f * std::sin(t * 0.30f)) *
                                 (0.50f + 0.50f * std::sin(t * 0.19f)));

            // Title / sanctuary / held lantern colours.
            mix += titleM * 0.017f * std::sin(kTau * 329.63f * t) * (0.60f + 0.40f * std::sin(t * 0.15f));
            mix += sanctuary * (0.026f * std::sin(kTau * 261.63f * t) +
                                0.017f * std::sin(kTau * 329.63f * t + 0.9f)) *
                   (0.75f + 0.25f * std::sin(t * 1.3f));
            mix += lantern * nightM * 0.015f * std::sin(kTau * 196.0f * t) * (0.85f + 0.15f * std::sin(t * 5.0f));

            // Event voices.
            for (Voice& v : voices) {
                if (!v.active) continue;
                if (v.delayFrames > 0) {
                    --v.delayFrames;
                    continue;
                }
                const float u = v.age / v.dur;
                float s = 0.0f;
                if (v.kind == 0) {
                    const float env = std::exp(-v.age * 4.5f / v.dur) * std::min(1.0f, v.age * 900.0f);
                    const float ph = kTau * v.f0 * v.age;
                    s = (std::sin(ph) +
                         0.34f * std::sin(2.01f * ph) * std::exp(-v.age * 5.0f / v.dur) +
                         0.13f * std::sin(3.02f * ph) * std::exp(-v.age * 8.0f / v.dur)) * env * v.amp;
                } else if (v.kind == 1) {
                    const float env = std::min(1.0f, v.age * 60.0f) * std::pow(std::max(0.0f, 1.0f - u), 1.8f);
                    v.noiseLp += (white - v.noiseLp) * 0.25f;
                    s = v.noiseLp * env * v.amp * 2.2f;
                } else {
                    const float env = std::min(1.0f, v.age * 14.0f) * std::pow(std::max(0.0f, 1.0f - u), 1.4f);
                    const float f = v.f0 * std::pow(v.f1 / v.f0, clampf(u, 0.0f, 1.0f));
                    v.phase += kTau * f * dt;
                    s = (std::sin(v.phase) + 0.25f * std::sin(2.0f * v.phase)) * env * v.amp;
                }
                v.age += dt;
                if (v.age >= v.dur) v.active = false;
                mix += s;
            }

            t += dt;
            if (t > 100000.0f) t = 0.0f;

            if (!en) mix = 0.0f;
            mix = std::tanh(mix * 1.25f) * 0.86f;
            out[i] = static_cast<int16_t>(std::lround(clampf(mix, -1.0f, 1.0f) * 32767.0f));
        }
    }

    void workerMain() {
        while (true) {
            int idx = 0;
            {
                std::unique_lock<std::mutex> lk(mutex);
                cv.wait(lk, [this] { return !running.load() || freeBuffers > 0; });
                if (!running.load()) break;
                idx = nextBuffer;
                nextBuffer = (nextBuffer + 1) % kBuffers;
                --freeBuffers;
            }
            synthBuffer(buffers[idx]);
            if (!running.load()) break;
            const SLresult r = (*queue)->Enqueue(queue, buffers[idx], kFrames * sizeof(int16_t));
            if (r != SL_RESULT_SUCCESS) {
                {
                    std::lock_guard<std::mutex> lk(mutex);
                    ++freeBuffers;
                }
                ALOGW("buffer enqueue failed (%u)", static_cast<unsigned>(r));
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
        }
    }

    bool start() {
        SLresult r = slCreateEngine(&engineObj, 0, nullptr, 0, nullptr, nullptr);
        if (r != SL_RESULT_SUCCESS) return false;
        r = (*engineObj)->Realize(engineObj, SL_BOOLEAN_FALSE);
        if (r != SL_RESULT_SUCCESS) return false;
        r = (*engineObj)->GetInterface(engineObj, SL_IID_ENGINE, &engine);
        if (r != SL_RESULT_SUCCESS) return false;

        r = (*engine)->CreateOutputMix(engine, &mixObj, 0, nullptr, nullptr);
        if (r != SL_RESULT_SUCCESS) return false;
        r = (*mixObj)->Realize(mixObj, SL_BOOLEAN_FALSE);
        if (r != SL_RESULT_SUCCESS) return false;

        SLDataLocator_AndroidSimpleBufferQueue locQueue = {SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, kBuffers};
        SLDataFormat_PCM format = {SL_DATAFORMAT_PCM, 1, SL_SAMPLINGRATE_22_05,
                                   SL_PCMSAMPLEFORMAT_FIXED_16, SL_PCMSAMPLEFORMAT_FIXED_16,
                                   SL_SPEAKER_FRONT_CENTER, SL_BYTEORDER_LITTLEENDIAN};
        SLDataSource source = {&locQueue, &format};
        SLDataLocator_OutputMix locMix = {SL_DATALOCATOR_OUTPUTMIX, mixObj};
        SLDataSink sink = {&locMix, nullptr};
        const SLInterfaceID ids[] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE};
        const SLboolean req[] = {SL_BOOLEAN_TRUE};
        r = (*engine)->CreateAudioPlayer(engine, &playerObj, &source, &sink, 1, ids, req);
        if (r != SL_RESULT_SUCCESS) return false;
        r = (*playerObj)->Realize(playerObj, SL_BOOLEAN_FALSE);
        if (r != SL_RESULT_SUCCESS) return false;
        r = (*playerObj)->GetInterface(playerObj, SL_IID_PLAY, &play);
        if (r != SL_RESULT_SUCCESS) return false;
        r = (*playerObj)->GetInterface(playerObj, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &queue);
        if (r != SL_RESULT_SUCCESS) return false;
        r = (*queue)->RegisterCallback(queue, &Impl::bqCallback, this);
        if (r != SL_RESULT_SUCCESS) return false;

        {
            std::lock_guard<std::mutex> lk(mutex);
            freeBuffers = kBuffers;
            nextBuffer = 0;
        }
        running.store(true);
        worker = std::thread([this] { workerMain(); });
        r = (*play)->SetPlayState(play, SL_PLAYSTATE_PLAYING);
        if (r != SL_RESULT_SUCCESS) {
            running.store(false);
            cv.notify_all();
            if (worker.joinable()) worker.join();
            return false;
        }
        ALOGI("OpenSL ES ambient synth started (%d Hz, %d x %d frames)", static_cast<int>(kRate), kBuffers, kFrames);
        return true;
    }

    void stop() {
        if (running.exchange(false)) {
            cv.notify_all();
            if (worker.joinable()) worker.join();
        }
        if (queue) { (*queue)->Clear(queue); queue = nullptr; }
        if (playerObj) { (*playerObj)->Destroy(playerObj); playerObj = nullptr; }
        play = nullptr;
        if (mixObj) { (*mixObj)->Destroy(mixObj); mixObj = nullptr; }
        if (engineObj) { (*engineObj)->Destroy(engineObj); engineObj = nullptr; }
        engine = nullptr;
    }
};

Audio::Audio() : impl_(new Impl()) {}

Audio::~Audio() {
    shutdown();
    delete impl_;
    impl_ = nullptr;
}

void Audio::init() {
    if (!impl_) return;
    if (impl_->engineObj) return;
    if (!impl_->start()) {
        ALOGW("OpenSL ES unavailable; continuing without audio");
        impl_->stop();
    }
}

void Audio::shutdown() {
    if (impl_) impl_->stop();
}

bool Audio::available() const {
    return impl_ && impl_->engineObj != nullptr;
}

void Audio::update(const Game& game) {
    if (!impl_) return;
    const uint32_t ev = game.takeSoundEvents();
    if (ev) impl_->pendingEvents.fetch_or(ev);
    const float sunH = game.sunHeightNow();
    impl_->nightBlend.store(1.0f - smoothstepf(-0.10f, 0.15f, sunH));
    impl_->titleLevel.store(game.mode() == ScreenMode::Title ? 1.0f : 0.0f);
    impl_->pausedLevel.store(game.mode() == ScreenMode::Paused ? 1.0f : 0.0f);
    impl_->sanctuaryLevel.store((game.mode() == ScreenMode::Playing && game.sanctuaryNow()) ? 1.0f : 0.0f);
    impl_->lanternLevel.store(game.player().lanternOn ? 1.0f : 0.0f);
    impl_->enabled.store(game.soundOn());
}

}  // namespace guchen
