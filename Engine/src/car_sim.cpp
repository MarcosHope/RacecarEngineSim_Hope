#include "car_sim.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr double SUBSTEP = 0.0005;   // matches the engine's internal step
constexpr float AIR_RHO = 1.225f;
constexpr float G_ACC = 9.81f;
constexpr float MPH60 = 26.8224f;    // 60 mph in m/s

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
}

void CarSim::reset(const CarConfig& cfg) {
    cfg_ = cfg;
    engine_.reset(cfg_.engine);
    engine_.load = 0.0f;   // the drivetrain is the load now, not the demo slider
    gear_ = 0;
    v_ = 0;
    odo_ = 0;
    frontWheelDeg_ = rearWheelDeg_ = 0;
    longG_ = 0;
    cutTimer_ = 0;
    blipping_ = false;
    wheelSpinVis_ = blockedVis_ = 0;
    slipRpm_ = 0;
    capEff_ = 0;
    driveForce_ = traction_ = drag_ = downforce_ = 0;
    brakeTempC_ = EngineSim::ambientTempC;
    timing_ = false;
    runTimer_ = 0;
    lastZeroSixty_ = 0;
    throttle = brake = 0;
}

float CarSim::brakeHeatFrac() const {
    // Discs start to glow visibly around 250 C and are white-hot by ~650 C.
    return clampf((brakeTempC_ - 120.0f) / 530.0f, 0.0f, 1.0f);
}

void CarSim::shiftUp() {
    if (gear_ == 0) { gear_ = 1; return; }           // engaging 1st, clutch handles it
    if (gear_ >= (int)cfg_.gearRatios.size() || cutTimer_ > 0) return;
    ++gear_;
    cutTimer_ = 0.12f;                               // sequential box: brief torque cut
    blipping_ = false;
}

void CarSim::shiftDown() {
    if (gear_ == 0 || cutTimer_ > 0) return;
    if (gear_ == 1) { gear_ = 0; return; }           // 1st -> neutral
    float newG = cfg_.gearRatios[gear_ - 2] * cfg_.finalDrive;
    float newRpm = (float)(v_ / cfg_.tireRadiusM * newG * 60.0 / (2.0 * 3.14159265));
    if (newRpm > cfg_.engine.redlineRpm * 1.02f) {   // would over-rev: refuse
        blockedVis_ = 1.2f;
        return;
    }
    --gear_;
    cutTimer_ = 0.15f;
    blipping_ = true;                                // auto rev-match blip
}

void CarSim::update(double dt) {
    dt = std::min(dt, 0.1);
    double remaining = dt;
    while (remaining > 1e-9) {
        double h = std::min(remaining, SUBSTEP);
        substep(h);
        remaining -= h;
    }
    wheelSpinVis_ = std::max(0.0f, wheelSpinVis_ - (float)dt);
    blockedVis_ = std::max(0.0f, blockedVis_ - (float)dt);
}

void CarSim::substep(double h) {
    float fh = (float)h;
    const float r = cfg_.tireRadiusM;
    const float m = cfg_.massKg;

    if (cutTimer_ > 0) cutTimer_ -= fh;

    // Driver -> engine throttle, overridden by the shift cut (0 on upshifts,
    // a rev-match blip on downshifts).
    float engThrottle = clampf(throttle, 0.0f, 1.0f);
    if (cutTimer_ > 0) engThrottle = blipping_ ? 0.6f : 0.0f;
    engine_.throttle = engThrottle;

    // ---- Clutch / gearbox coupling ----
    float G = gear_ > 0 ? cfg_.gearRatios[gear_ - 1] * cfg_.finalDrive : 0.0f;
    downforce_ = 0.5f * AIR_RHO * cfg_.clA * (float)(v_ * v_);
    traction_ = cfg_.muLong * (cfg_.staticDriveFrac * m * G_ACC + cfg_.dfRearFrac * downforce_);

    float clutchTorque = 0.0f;
    bool spinning = false;
    if (G > 0.0f) {
        float omegaEng = (float)engine_.omegaRadS();
        float omegaIn = (float)(v_ / r) * G;
        float slip = omegaEng - omegaIn;
        slipRpm_ = slip * 60.0f / (2.0f * 3.14159265f);

        // Auto-clutch: capacity fades to zero below ~1100 rpm so the engine
        // can't stall at a standstill — like a driver feathering the pedal.
        float rpm = (float)engine_.rpm();
        float engage = clampf((rpm - 1100.0f) / 900.0f, 0.0f, 1.0f);
        capEff_ = cfg_.clutchCapNm * engage * engage;

        clutchTorque = clampf(cfg_.clutchViscNm * slip, -capEff_, capEff_);

        float rawForce = clutchTorque * G * cfg_.drivelineEff / r;
        driveForce_ = clampf(rawForce, -traction_, traction_);
        spinning = rawForce > traction_ * 1.02f;

        // Reaction the engine feels. When the tires are spinning, the wheels
        // can't react the full clutch torque, so the engine sheds load and flares.
        engine_.externalLoadNm = driveForce_ * r / (G * cfg_.drivelineEff);
    } else {
        slipRpm_ = 0;
        capEff_ = 0;
        driveForce_ = 0;
        engine_.externalLoadNm = 0.0f;
    }
    if (spinning) wheelSpinVis_ = 0.25f;

    engine_.update(h);

    // ---- Vehicle longitudinal dynamics ----
    drag_ = 0.5f * AIR_RHO * cfg_.cdA * (float)(v_ * v_);
    float rollRes = v_ > 0.2 ? cfg_.crr * m * G_ACC : 0.0f;
    float brakeForce = clampf(brake, 0.0f, 1.0f) * cfg_.brakeFactor
                       * cfg_.muLong * (m * G_ACC + downforce_);

    float accel = (driveForce_ - drag_ - rollRes - brakeForce) / m;
    double vNew = v_ + accel * h;
    if (vNew < 0.0) vNew = 0.0;                     // no reverse gear in a formula car
    float actualAccel = (float)((vNew - v_) / h);
    v_ = vNew;
    odo_ += v_ * h;

    // ---- Brake disc temperature: the friction power (brake force x speed) goes
    // into the discs; they shed it by convection, faster the quicker you're going.
    float brakePowerW = brakeForce * (float)v_;
    float coolW = (12.0f + 0.9f * (float)v_) * (brakeTempC_ - EngineSim::ambientTempC);
    brakeTempC_ += (brakePowerW * 0.00035f - coolW * 0.02f) * fh;
    if (brakeTempC_ < EngineSim::ambientTempC) brakeTempC_ = EngineSim::ambientTempC;

    longG_ += (actualAccel / G_ACC - longG_) * (fh / (fh + 0.15f));

    // Wheel rotation for the visuals; spinning rears turn at engine speed.
    float wheelRate = (float)(v_ / r);
    frontWheelDeg_ = std::fmod(frontWheelDeg_ + wheelRate * (180.0f / 3.14159265f) * fh, 360.0f);
    float rearRate = (spinning && G > 0.0f) ? (float)engine_.omegaRadS() / G : wheelRate;
    rearWheelDeg_ = std::fmod(rearWheelDeg_ + rearRate * (180.0f / 3.14159265f) * fh, 360.0f);

    // ---- 0-60 mph timer ----
    if (v_ < 0.3 && !timing_) {
        runTimer_ = 0;
        timing_ = true;   // armed at (near) standstill
    }
    if (timing_) {
        if (v_ > 0.3) runTimer_ += fh;
        if (v_ >= MPH60) {
            lastZeroSixty_ = runTimer_;
            timing_ = false;
        }
    }
}
