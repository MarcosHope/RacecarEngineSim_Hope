// 4-stroke engine simulation. Pure physics/state — no rendering or UI includes.
//
// Conventions:
//  - A full 4-stroke cycle is 720 degrees of crank rotation.
//  - Per-cylinder cycle angle 0 = TDC at start of the power stroke:
//      [0,180) power, [180,360) exhaust, [360,540) intake, [540,720) compression.
//  - Cylinder phase offsets are derived from the firing order: the k-th cylinder
//    in the order fires k * (720/n) degrees after cylinder firingOrder[0].
#pragma once
#include "engine_config.h"
#include <vector>

enum class Stroke { Power, Exhaust, Intake, Compression };

const char* strokeName(Stroke s);

struct CylinderState {
    float cycleDeg = 0;        // 0..720 within this cylinder's own cycle
    Stroke stroke = Stroke::Intake;
    float pistonTravel = 0;    // distance of wrist pin from crank axis, along the bore (m)
    float rodTiltRad = 0;      // connecting-rod angle from the bore axis
    float crankPinRad = 0;     // crank-pin angle in the cylinder's local frame (0 = toward piston)
    float intakeLift = 0;      // 0..1 normalized valve lift
    float exhaustLift = 0;     // 0..1
    float combustion = 0;      // 0..1, decaying flash after ignition (drives torque pulse + visuals)
};

class EngineSim {
public:
    // --- control inputs (set these, then call update) ---
    float throttle = 0.0f;       // 0..1 driver demand
    float load = 0.15f;          // 0..1 external load (like a dyno brake / driving resistance)
    float externalLoadNm = 0.0f; // torque a drivetrain applies at the crank (Nm); negative
                                 // means the wheels are driving the engine (overrun)
    bool ignition = true;
    float fuelBurnScale = 20.0f; // consumption multiplier so the tank visibly depletes; 1 = realistic

    void reset(const EngineConfig& cfg, float startTempC = 65.0f);
    void update(double dt);      // advances the sim; internally substeps for stability
    void refuel();

    // --- outputs ---
    const EngineConfig& config() const { return cfg_; }
    double rpm() const { return rpm_; }
    double omegaRadS() const { return omega_; }
    double crankAngleDeg() const { return crankDeg_; }        // 0..720
    float coolantTempC() const { return tempC_; }
    float fuelLiters() const { return fuelL_; }
    float fuelFraction() const { return fuelL_ / cfg_.tankLiters; }
    float boostPsi() const { return boostPsi_; }
    float turboSpoolFrac() const;                             // 0..1, how "on boost" the turbos are
    float turboAngleDeg() const { return turboAngleDeg_; }    // visual turbine shaft angle
    float torqueNm() const { return smoothedTorque_; }

    bool starterActive() const { return starterOn_; }
    bool revLimiterActive() const { return limiterOn_; }
    bool overheated() const { return tempC_ >= overheatTempC; }
    bool tempWarning() const { return tempC_ >= warnTempC; }
    bool lowFuel() const { return fuelFraction() < 0.12f; }
    bool outOfFuel() const { return fuelL_ <= 0.0f; }
    bool running() const { return rpm_ > 350.0; }

    const std::vector<CylinderState>& cylinders() const { return cyl_; }
    int cylinderPhaseIndex(int cylIndex) const { return phaseIndex_[cylIndex]; } // position in firing order
    int mostRecentlyFired() const;                            // 0-based cylinder index, -1 if none

    static constexpr float ambientTempC = 21.0f;
    static constexpr float warnTempC = 110.0f;
    static constexpr float overheatTempC = 120.0f;

private:
    void substep(double h);
    void updateCylinderStates();

    EngineConfig cfg_;
    std::vector<int> phaseIndex_;    // cylinder index -> position in firing order (0-based)
    std::vector<CylinderState> cyl_;
    std::vector<float> fireStrength_; // captured combustion strength at each cylinder's last TDC-fire

    double omega_ = 0;               // crank angular velocity, rad/s
    double rpm_ = 0;
    double crankDeg_ = 0;            // 0..720
    float tempC_ = ambientTempC;
    float fuelL_ = 0;
    float boostPsi_ = 0;
    float turboAngleDeg_ = 0;
    float smoothedTorque_ = 0;
    bool starterOn_ = false;
    bool limiterOn_ = false;

    float crankR_ = 0;               // crank throw radius (m) = stroke/2
    float rodL_ = 0;                 // rod length (m)
    float pulseNorm_ = 1.0f;         // normalizes combustion pulses so mean torque == peakTorqueNm
};
