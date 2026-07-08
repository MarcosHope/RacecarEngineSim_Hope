// Longitudinal vehicle simulation. Owns an EngineSim and couples it to the
// rear wheels through a slipping clutch and a sequential gearbox:
//
//   engine crank <-> clutch (viscous when nearly locked, torque-capped when
//   slipping) <-> gearbox * final drive <-> rear tires (traction-limited)
//   <-> vehicle mass vs. aero drag, rolling resistance, brakes.
//
// The clutch torque is fed back into the engine as externalLoadNm, so the
// engine bogs on launch, flares on wheelspin, and engine-brakes on overrun —
// none of that is scripted.
#pragma once
#include "car_config.h"
#include "engine_sim.h"

class CarSim {
public:
    // --- driver inputs ---
    float throttle = 0.0f; // 0..1
    float brake = 0.0f;    // 0..1

    void reset(const CarConfig& cfg);
    void update(double dt);
    void shiftUp();
    void shiftDown();       // from 1st goes to neutral; blocked if it would over-rev
    void refuel() { engine_.refuel(); }

    EngineSim& engine() { return engine_; }
    const EngineSim& engine() const { return engine_; }
    const CarConfig& config() const { return cfg_; }

    // --- outputs ---
    int gear() const { return gear_; }               // 0 = neutral, 1..N
    double speedMS() const { return v_; }
    float speedMph() const { return (float)(v_ * 2.23694); }
    float speedKph() const { return (float)(v_ * 3.6); }
    float longG() const { return longG_; }
    double odometerM() const { return odo_; }

    float frontWheelAngleDeg() const { return frontWheelDeg_; }
    float rearWheelAngleDeg() const { return rearWheelDeg_; }

    bool wheelSpin() const { return wheelSpinVis_ > 0.0f; }
    bool shiftCutActive() const { return cutTimer_ > 0.0f; }
    bool downshiftBlocked() const { return blockedVis_ > 0.0f; }
    float clutchSlipRpm() const { return slipRpm_; }
    bool clutchOpen() const { return gear_ == 0 || capEff_ < 1.0f; }

    float driveForceN() const { return driveForce_; }
    float tractionLimitN() const { return traction_; }
    float dragN() const { return drag_; }
    float downforceN() const { return downforce_; }
    float downforceFrontN() const { return downforce_ * (1.0f - cfg_.dfRearFrac); }
    float downforceRearN() const { return downforce_ * cfg_.dfRearFrac; }
    float dragPowerKW() const { return (float)(drag_ * v_ / 1000.0); }

    float brakeTempC() const { return brakeTempC_; }
    float brakeHeatFrac() const;   // 0..1 for the disc glow: 0 at ambient, 1 when glowing hot

    // Standing-start 0-60 mph timing: arms when stopped, reports the last run.
    float lastZeroSixty() const { return lastZeroSixty_; }
    bool timingRun() const { return timing_; }

private:
    void substep(double h);

    CarConfig cfg_;
    EngineSim engine_;

    int gear_ = 0;
    double v_ = 0;          // m/s
    double odo_ = 0;
    float frontWheelDeg_ = 0, rearWheelDeg_ = 0;
    float longG_ = 0;

    float cutTimer_ = 0;    // ignition-style torque cut during a shift
    bool blipping_ = false; // downshift rev-match blip during the cut
    float wheelSpinVis_ = 0;
    float blockedVis_ = 0;
    float slipRpm_ = 0;
    float capEff_ = 0;

    float driveForce_ = 0, traction_ = 0, drag_ = 0, downforce_ = 0;
    float brakeTempC_ = 21.0f;   // disc temperature; heats with braking energy, cools with airflow

    bool timing_ = false;
    float runTimer_ = 0;
    float lastZeroSixty_ = 0;
};
