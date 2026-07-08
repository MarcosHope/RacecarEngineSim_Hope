#include "engine_sim.h"
#include <algorithm>
#include <cmath>

// Local PI so this file stays free of mathlib/rendering includes.
#define PI_ES 3.14159265358979f

namespace {

constexpr double SUBSTEP = 0.0005;   // 0.5 ms physics substep
constexpr float RAD_PER_RPM = 2.0f * PI_ES / 60.0f;

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Torque pulse shape over the power stroke: cylinder pressure decays as the gas
// expands, while the rod's lever arm on the crank goes as sin(angle). Peaks ~40 deg ATDC.
float pulseShape(float powerDeg) {
    if (powerDeg < 0.0f || powerDeg >= 180.0f) return 0.0f;
    return std::exp(-powerDeg / 70.0f) * std::sin(powerDeg * 3.14159265f / 180.0f);
}

float smoothstepf(float lo, float hi, float x) {
    float t = clampf((x - lo) / (hi - lo), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

} // namespace

const char* strokeName(Stroke s) {
    switch (s) {
        case Stroke::Power:       return "Power";
        case Stroke::Exhaust:     return "Exhaust";
        case Stroke::Intake:      return "Intake";
        case Stroke::Compression: return "Compression";
    }
    return "?";
}

void EngineSim::reset(const EngineConfig& cfg, float startTempC) {
    cfg_ = cfg;
    int n = cfg_.cylinders;

    phaseIndex_.assign(n, 0);
    for (int k = 0; k < (int)cfg_.firingOrder.size(); ++k)
        phaseIndex_[cfg_.firingOrder[k] - 1] = k;

    cyl_.assign(n, CylinderState{});
    fireStrength_.assign(n, 0.0f);

    crankR_ = cfg_.strokeMM * 0.001f * 0.5f;
    rodL_   = cfg_.rodLengthMM * 0.001f;

    // Normalize combustion pulses: with strength 1 on every cylinder, the
    // cycle-averaged total torque should equal exactly cfg.peakTorqueNm.
    double integ = 0.0;
    for (int a = 0; a < 180; ++a) integ += pulseShape((float)a + 0.5f);
    double meanPulse = (double)n * integ / 720.0;
    pulseNorm_ = (float)(1.0 / meanPulse);

    omega_ = 0.0;
    rpm_ = 0.0;
    crankDeg_ = 0.0;
    externalLoadNm = 0.0f;
    tempC_ = startTempC;
    fuelL_ = cfg_.tankLiters;
    boostPsi_ = 0.0f;
    turboAngleDeg_ = 0.0f;
    smoothedTorque_ = 0.0f;
    starterOn_ = false;
    limiterOn_ = false;
    updateCylinderStates();
}

void EngineSim::refuel() { fuelL_ = cfg_.tankLiters; }

float EngineSim::turboSpoolFrac() const {
    return cfg_.maxBoostPsi > 0.0f ? boostPsi_ / cfg_.maxBoostPsi : 0.0f;
}

int EngineSim::mostRecentlyFired() const {
    int best = -1;
    float bestCyc = 1e9f;
    for (int i = 0; i < (int)cyl_.size(); ++i) {
        if (fireStrength_[i] > 0.01f && cyl_[i].cycleDeg < bestCyc) {
            bestCyc = cyl_[i].cycleDeg;
            best = i;
        }
    }
    return best;
}

void EngineSim::update(double dt) {
    dt = std::min(dt, 0.1);

    double remaining = dt;
    while (remaining > 1e-9) {
        double h = std::min(remaining, SUBSTEP);
        substep(h);
        remaining -= h;
    }

    float fdt = (float)dt;
    float rpmFrac = clampf((float)rpm_ / cfg_.redlineRpm, 0.0f, 1.2f);
    bool combustionPossible = ignition && fuelL_ > 0.0f;

    // ---- Turbo boost: builds with rpm + throttle, first-order lag (slow spool at
    // low rpm, quick dump on throttle lift). NA engines simply keep boost at 0.
    if (cfg_.hasTurbo) {
        float spoolRpm = smoothstepf(1800.0f, 4200.0f, (float)rpm_);
        float thBoost = clampf((throttle - 0.15f) / 0.85f, 0.0f, 1.0f);
        float target = combustionPossible ? cfg_.maxBoostPsi * spoolRpm * thBoost : 0.0f;
        float tau = (target > boostPsi_) ? (1.2f - 0.95f * spoolRpm)  // spool-up lag
                                         : 0.15f;                     // blow-off / dump
        boostPsi_ += (target - boostPsi_) * (1.0f - std::exp(-fdt / tau));

        float speedFrac = 0.15f * rpmFrac + 0.85f * turboSpoolFrac();
        turboAngleDeg_ = std::fmod(turboAngleDeg_ + (200.0f + 2800.0f * speedFrac) * fdt, 360.0f);
    }

    // ---- Temperature: heat scales with produced power (and a bit extra with
    // boost), cooling with radiator/water-pump flow and the gap above ambient.
    float ratedPower = cfg_.peakTorqueNm * (cfg_.redlineRpm * 0.85f * RAD_PER_RPM);
    float power = smoothedTorque_ * (float)omega_;
    float p = clampf(power / ratedPower, 0.0f, 1.3f);
    float boostFrac = turboSpoolFrac();
    float heatIn = running() ? (0.80f + 1.25f * p + 0.35f * boostFrac) : 0.0f;
    float coolK = 0.012f + 0.005f * rpmFrac;
    tempC_ += (heatIn - coolK * (tempC_ - ambientTempC)) * fdt;
    tempC_ = std::max(tempC_, ambientTempC);

    // ---- Fuel: idle bleed + flow proportional to displacement * rpm * throttle,
    // with boosted air demanding proportionally more fuel.
    if (combustionPossible && rpm_ > 100.0) {
        float idleGov = clampf((cfg_.idleRpm * 1.05f - (float)rpm_) / 400.0f, 0.0f, 0.25f);
        float thEff = std::max(throttle, idleGov);
        float lps = 0.00018f + 3.5e-7f * cfg_.displacementL * (float)rpm_ * thEff
                                     * (1.0f + boostPsi_ / 14.7f);
        fuelL_ = std::max(0.0f, fuelL_ - lps * fuelBurnScale * fdt);
    }

    updateCylinderStates();
}

void EngineSim::substep(double h) {
    int n = cfg_.cylinders;
    float phaseStep = 720.0f / (float)n;

    // Rev limiter (fuel/spark cut with hysteresis) — engine bounces off redline.
    if (rpm_ > cfg_.redlineRpm) limiterOn_ = true;
    else if (rpm_ < cfg_.redlineRpm * 0.98) limiterOn_ = false;

    bool combustionActive = ignition && fuelL_ > 0.0f && !limiterOn_;

    // Idle governor: a small amount of "throttle" the ECU adds to hold idle.
    float idleGov = 0.0f;
    if (combustionActive)
        idleGov = clampf((cfg_.idleRpm * 1.05f - (float)rpm_) / 400.0f, 0.0f, 0.25f);
    float thEff = std::max(throttle, idleGov);

    // Volumetric-efficiency-ish torque curve: peaks at peakTorqueRpm, tails off
    // toward idle and redline.
    float x = ((float)rpm_ - cfg_.peakTorqueRpm) / (cfg_.redlineRpm - cfg_.idleRpm);
    float ve = clampf(1.0f - 0.55f * x * x, 0.30f, 1.0f);

    float boostMult = 1.0f + cfg_.boostTorqueGain * turboSpoolFrac();

    // Overheat derate: 100% torque up to 115 C, fading to 35% by 128 C.
    float derate = 1.0f - 0.65f * clampf((tempC_ - 115.0f) / 13.0f, 0.0f, 1.0f);

    // ---- Per-cylinder combustion torque. Each cylinder's pulse strength is
    // sampled at its ignition point (TDC), so a throttle change affects the
    // *next* firing, not one already burning.
    float combustionTorque = 0.0f;
    for (int i = 0; i < n; ++i) {
        float phase = phaseIndex_[i] * phaseStep;
        float cyc = (float)std::fmod(crankDeg_ - phase + 1440.0, 720.0);
        float prev = cyl_[i].cycleDeg;
        cyl_[i].cycleDeg = cyc;
        if (cyc < prev - 360.0f) // wrapped 720 -> 0: this cylinder just ignited
            fireStrength_[i] = combustionActive ? thEff * ve : 0.0f;
        combustionTorque += fireStrength_[i] * pulseShape(cyc);
    }
    combustionTorque *= pulseNorm_ * cfg_.peakTorqueNm * boostMult * derate;

    // Starter motor: cranks whenever the engine should run but is below idle.
    if (ignition && fuelL_ > 0.0f && rpm_ < cfg_.idleRpm * 0.55) starterOn_ = true;
    if (!ignition || fuelL_ <= 0.0f || rpm_ > cfg_.idleRpm * 0.75) starterOn_ = false;
    float starterTorque = starterOn_ ? 0.30f * cfg_.peakTorqueNm : 0.0f;

    float rpmFrac = (float)rpm_ / cfg_.redlineRpm;
    float frictionTorque = cfg_.peakTorqueNm * (0.035f + 0.11f * rpmFrac * rpmFrac) + 2.0f;
    float loadTorque = load * cfg_.peakTorqueNm * 1.3f * clampf(rpmFrac, 0.0f, 1.2f)
                       + externalLoadNm;

    float netTorque = combustionTorque + starterTorque - frictionTorque - loadTorque;
    omega_ += (double)(netTorque / cfg_.crankInertia) * h;
    if (omega_ < 0.0) omega_ = 0.0;

    crankDeg_ = std::fmod(crankDeg_ + omega_ * (180.0 / 3.14159265358979) * h, 720.0);
    rpm_ = omega_ * 60.0 / (2.0 * 3.14159265358979);

    // Low-passed torque for readouts and the heat model.
    float alpha = (float)(h / (h + 0.25));
    smoothedTorque_ += (combustionTorque - smoothedTorque_) * alpha;
}

void EngineSim::updateCylinderStates() {
    for (int i = 0; i < (int)cyl_.size(); ++i) {
        CylinderState& c = cyl_[i];
        float cyc = c.cycleDeg;

        if (cyc < 180.0f)      c.stroke = Stroke::Power;
        else if (cyc < 360.0f) c.stroke = Stroke::Exhaust;
        else if (cyc < 540.0f) c.stroke = Stroke::Intake;
        else                   c.stroke = Stroke::Compression;

        // Slider-crank kinematics (piston position repeats every 360 crank degrees).
        float th = std::fmod(cyc, 360.0f) * 3.14159265f / 180.0f;
        float s = crankR_ * std::sin(th);
        c.pistonTravel = crankR_ * std::cos(th) + std::sqrt(rodL_ * rodL_ - s * s);
        c.rodTiltRad = std::asin(s / rodL_);
        c.crankPinRad = th;

        // Valve lift: half-sine bumps with a little real-world overlap around
        // exhaust TDC (exhaust closes just after 360, intake opens just before).
        auto lift = [cyc](float open, float close) {
            if (cyc < open || cyc > close) return 0.0f;
            return std::sin((cyc - open) / (close - open) * 3.14159265f);
        };
        c.exhaustLift = lift(150.0f, 380.0f);
        c.intakeLift  = lift(340.0f, 580.0f);

        // Combustion flash: bright at ignition, gone by ~80 deg into the power stroke.
        c.combustion = cyc < 80.0f ? fireStrength_[i] * (1.0f - cyc / 80.0f) : 0.0f;
    }
}
