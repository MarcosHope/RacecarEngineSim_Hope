// Real-time engine audio, synthesized from simulation state. No sound files and
// no external library: on Windows it streams generated PCM through the built-in
// waveOut API on a background thread. On other platforms it compiles to a no-op.
//
// The engine note is built from the firing frequency (rpm x cylinders/2 / 60),
// so pitch and character track the sim exactly; throttle sets loudness, boost
// adds a turbo whistle, the rev limiter chops it, and the starter chugs.
#pragma once

class EngineAudio {
public:
    bool start();       // returns false if audio device could not be opened
    void shutdown();

    // Push the latest engine state (call once per frame). `order` is the number
    // of firing events per crank revolution (cylinders / 2 for a 4-stroke).
    void update(float rpm, float order, float throttle, float boostFrac,
                float windFrac, bool running, bool limiter, bool cranking);

    void setVolume(float v01);   // 0..1 master volume
    bool available() const { return started_; }

private:
    bool started_ = false;
    void* impl_ = nullptr;       // opaque platform state
};
