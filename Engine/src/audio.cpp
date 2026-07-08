#include "audio.h"

#ifdef _WIN32

#include <windows.h>
#include <mmsystem.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <thread>
#include <vector>

namespace {

constexpr int SAMPLE_RATE = 44100;
constexpr int BUF_SAMPLES = 1024;     // ~23 ms per buffer
constexpr int NUM_BUFFERS = 4;
constexpr float TWO_PI = 6.28318530718f;

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

struct AudioImpl {
    HWAVEOUT hwo = nullptr;
    HANDLE event = nullptr;
    WAVEHDR hdr[NUM_BUFFERS] = {};
    std::vector<int16_t> buf[NUM_BUFFERS];
    std::thread thread;
    std::atomic<bool> threadRun{false};

    // Targets set by the app thread.
    std::atomic<float> tRpm{0}, tOrder{2}, tThrottle{0}, tBoost{0}, tWind{0}, tVol{0.6f};
    std::atomic<bool> tRunning{false}, tLimiter{false}, tCranking{false};

    // Smoothed state owned by the audio thread.
    float rpm = 0, order = 2, throttle = 0, boost = 0, wind = 0, vol = 0.6f;
    float running = 0, cranking = 0;
    double crankPhase = 0, subPhase = 0, turboPhase = 0, limPhase = 0;
    uint32_t noise = 0x1234567u;

    float white() {
        noise = noise * 1664525u + 1013904223u;
        return (float)((int32_t)noise) / 2147483648.0f;
    }

    void fill(int16_t* out, int n) {
        // Slew targets toward their latest values once per buffer (per-sample
        // interpolation keeps pitch/volume glides click-free).
        float rpmT = tRpm.load(), orderT = tOrder.load(), thrT = tThrottle.load();
        float boostT = tBoost.load(), windT = tWind.load(), volT = tVol.load();
        float runT = tRunning.load() ? 1.0f : 0.0f;
        float crkT = tCranking.load() ? 1.0f : 0.0f;
        bool limiter = tLimiter.load();

        float lowNoise = 0;
        for (int i = 0; i < n; ++i) {
            float a = 1.0f / n;
            rpm += (rpmT - rpm) * 0.0009f;
            order += (orderT - order) * a;
            throttle += (thrT - throttle) * 0.004f;
            boost += (boostT - boost) * 0.002f;
            wind += (windT - wind) * 0.002f;
            vol += (volT - vol) * 0.01f;
            running += (runT - running) * 0.0006f;
            cranking += (crkT - cranking) * 0.02f;

            float rpmFrac = clampf(rpm / 7000.0f, 0.0f, 1.2f);
            float firingHz = rpm / 60.0f * order;
            if (firingHz < 1.0f) firingHz = 1.0f;

            crankPhase += firingHz / SAMPLE_RATE;
            subPhase += (firingHz * 0.5f) / SAMPLE_RATE;    // half-order burble
            if (crankPhase > 1.0) crankPhase -= 1.0;
            if (subPhase > 1.0) subPhase -= 1.0;

            // Engine tone: a few harmonics of the firing frequency (buzzy saw)
            // plus a half-order component for the lumpy V/burble character.
            float eng = 0;
            eng += 0.60f * std::sin(TWO_PI * (float)crankPhase);
            eng += 0.30f * std::sin(TWO_PI * 2.0f * (float)crankPhase);
            eng += 0.18f * std::sin(TWO_PI * 3.0f * (float)crankPhase);
            eng += 0.10f * std::sin(TWO_PI * 4.0f * (float)crankPhase);
            eng += 0.22f * std::sin(TWO_PI * (float)subPhase);

            // Combustion roughness: noise gated by the firing pulse.
            float pulse = 0.5f + 0.5f * std::sin(TWO_PI * (float)crankPhase);
            lowNoise += (white() - lowNoise) * 0.25f;        // 1-pole low-pass
            eng += lowNoise * 0.35f * pulse;

            float engAmp = (0.16f + 0.72f * throttle) * running;

            // Starter: slow chug + a weak whir while cranking below idle.
            float crank = 0;
            if (cranking > 0.01f) {
                float chugHz = 6.0f + 4.0f * cranking;
                crankPhase += 0; // (crank shares firing phase; keep simple)
                float chug = 0.5f + 0.5f * std::sin(TWO_PI * chugHz * (float)i / SAMPLE_RATE);
                crank = cranking * (0.25f * std::sin(TWO_PI * 90.0f * (float)i / SAMPLE_RATE) * chug
                                    + 0.15f * white() * chug);
            }

            // Turbo whistle rises in pitch and level with boost + rpm.
            float turbo = 0;
            if (boost > 0.01f) {
                float fT = 1800.0f + 7000.0f * rpmFrac;
                turboPhase += fT / SAMPLE_RATE;
                if (turboPhase > 1.0) turboPhase -= 1.0;
                turbo = boost * boost * 0.05f * std::sin(TWO_PI * (float)turboPhase);
            }

            // Wind/road rush for the cars, scaled by speed.
            float windS = wind * 0.05f * lowNoise * 3.0f;

            float s = eng * engAmp + crank + turbo + windS;

            // Rev limiter: chop the sound ~14 Hz for the bounce-off-redline bap.
            if (limiter) {
                limPhase += 14.0f / SAMPLE_RATE;
                if (limPhase > 1.0) limPhase -= 1.0;
                s *= (limPhase < 0.5) ? 1.0f : 0.15f;
            }

            s *= vol * 0.85f;
            s = clampf(s, -1.0f, 1.0f);
            out[i] = (int16_t)(s * 32000.0f);
        }
    }
};

DWORD WINAPI audioThread(LPVOID param) {
    AudioImpl* a = (AudioImpl*)param;
    while (a->threadRun.load()) {
        for (int i = 0; i < NUM_BUFFERS; ++i) {
            if (a->hdr[i].dwFlags & WHDR_DONE || !(a->hdr[i].dwFlags & WHDR_INQUEUE)) {
                a->fill((int16_t*)a->hdr[i].lpData, BUF_SAMPLES);
                a->hdr[i].dwFlags &= ~WHDR_DONE;
                waveOutWrite(a->hwo, &a->hdr[i], sizeof(WAVEHDR));
            }
        }
        WaitForSingleObject(a->event, 100);
    }
    return 0;
}

} // namespace

bool EngineAudio::start() {
    AudioImpl* a = new AudioImpl();
    impl_ = a;

    WAVEFORMATEX wfx = {};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 1;
    wfx.nSamplesPerSec = SAMPLE_RATE;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = wfx.nChannels * wfx.wBitsPerSample / 8;
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

    a->event = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (waveOutOpen(&a->hwo, WAVE_MAPPER, &wfx, (DWORD_PTR)a->event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        CloseHandle(a->event);
        delete a;
        impl_ = nullptr;
        return false;
    }

    a->threadRun.store(true);
    for (int i = 0; i < NUM_BUFFERS; ++i) {
        a->buf[i].assign(BUF_SAMPLES, 0);
        a->hdr[i] = {};
        a->hdr[i].lpData = (LPSTR)a->buf[i].data();
        a->hdr[i].dwBufferLength = BUF_SAMPLES * sizeof(int16_t);
        waveOutPrepareHeader(a->hwo, &a->hdr[i], sizeof(WAVEHDR));
        a->fill(a->buf[i].data(), BUF_SAMPLES);
        waveOutWrite(a->hwo, &a->hdr[i], sizeof(WAVEHDR));
    }

    a->thread = std::thread([a]() { audioThread(a); });
    started_ = true;
    return true;
}

void EngineAudio::shutdown() {
    if (!impl_) return;
    AudioImpl* a = (AudioImpl*)impl_;
    a->threadRun.store(false);
    SetEvent(a->event);
    if (a->thread.joinable()) a->thread.join();
    waveOutReset(a->hwo);
    for (int i = 0; i < NUM_BUFFERS; ++i)
        waveOutUnprepareHeader(a->hwo, &a->hdr[i], sizeof(WAVEHDR));
    waveOutClose(a->hwo);
    CloseHandle(a->event);
    delete a;
    impl_ = nullptr;
    started_ = false;
}

void EngineAudio::update(float rpm, float order, float throttle, float boostFrac,
                         float windFrac, bool running, bool limiter, bool cranking) {
    if (!impl_) return;
    AudioImpl* a = (AudioImpl*)impl_;
    a->tRpm.store(rpm);
    a->tOrder.store(order);
    a->tThrottle.store(throttle);
    a->tBoost.store(boostFrac);
    a->tWind.store(windFrac);
    a->tRunning.store(running);
    a->tLimiter.store(limiter);
    a->tCranking.store(cranking);
}

void EngineAudio::setVolume(float v01) {
    if (!impl_) return;
    ((AudioImpl*)impl_)->tVol.store(clampf(v01, 0.0f, 1.0f));
}

#else // non-Windows: no-op audio

bool EngineAudio::start() { return false; }
void EngineAudio::shutdown() {}
void EngineAudio::update(float, float, float, float, float, bool, bool, bool) {}
void EngineAudio::setVolume(float) {}

#endif
