// Data-driven car definition, same philosophy as engine_config.h: the vehicle
// simulation and renderer read everything from this struct, so cars can be
// added without touching the sim.
#pragma once
#include "engine_config.h"
#include <string>
#include <vector>

enum class BodyStyle { OpenWheel, Prototype };

struct CarConfig {
    std::string name;
    std::string blurb;              // one-line description under the mode picker
    EngineConfig engine;
    BodyStyle bodyStyle = BodyStyle::OpenWheel;

    // Mass / tires
    float massKg = 717.0f;          // with driver
    float tireRadiusM = 0.26f;
    float muLong = 1.4f;            // slick longitudinal grip coefficient
    float staticDriveFrac = 0.62f;  // share of weight on the driven axle incl. launch transfer
    float dfRearFrac = 0.55f;       // share of downforce on the rear axle

    // Drivetrain
    std::vector<float> gearRatios;  // gearbox ratios, 1st..top
    float finalDrive = 3.15f;
    float drivelineEff = 0.92f;
    float clutchCapNm = 350.0f;     // max torque the clutch can transmit
    float clutchViscNm = 80.0f;     // Nm per rad/s of slip once nearly locked

    // Aero / resistance
    float cdA = 0.62f;              // drag area (m^2)
    float clA = 1.70f;              // downforce area (m^2)
    float crr = 0.015f;             // rolling resistance coefficient
    float brakeFactor = 0.95f;      // fraction of total grip usable at full brake pedal

    // Visual dimensions / mounting
    float wheelbase = 2.67f;
    float trackF = 1.45f;
    float trackR = 1.40f;
    float tireWidthF = 0.19f;
    float tireWidthR = 0.24f;
    float suspInnerF = 0.17f;       // chassis-side wishbone pickup half-width
    float suspInnerR = 0.15f;
    float engineMountX = -0.72f;    // where the engine sits (crank height = engineMountY)
    float engineMountY = 0.26f;
    float aeroFrontX = 1.95f;       // front aero device, for the downforce arrow
    float aeroFrontY = 0.12f;
    float aeroRearX = -1.62f;       // rear wing, for the downforce arrow
    float aeroRearY = 0.82f;
};

// SCCA Formula Enterprises 2: spec open-wheel car built around the sealed
// Mazda MZR 2.0 and a 6-speed sequential gearbox. ~717 kg with driver,
// front + rear wings, 13-inch slicks.
inline CarConfig makeFE2() {
    CarConfig c;
    c.name = "FE2 Formula Car (Mazda MZR)";
    c.blurb = "SCCA Formula Enterprises 2 - spec open-wheeler, Mazda MZR 2.0";
    c.engine = makeMazdaMZR20();
    c.bodyStyle = BodyStyle::OpenWheel;
    c.massKg = 717.0f;
    c.tireRadiusM = 0.26f;
    c.gearRatios = {2.42f, 1.81f, 1.44f, 1.20f, 1.03f, 0.90f};
    c.finalDrive = 3.15f;
    return c;
}

// LMP3-style prototype: the class really runs a spec Nissan V8, but the class
// numbers (~1030 kg with driver, ~440 hp, heavy downforce, ~170 mph) suit the
// 3.5L twin-turbo V6 almost exactly, so this is that engine in an LMP3 chassis.
inline CarConfig makeLMP3() {
    CarConfig c;
    c.name = "LMP3 Prototype (3.5L TT V6)";
    c.blurb = "LMP3-class prototype chassis around the twin-turbo V6, big aero";
    c.engine = makeV6TwinTurbo35();
    c.bodyStyle = BodyStyle::Prototype;
    c.massKg = 1030.0f;
    c.tireRadiusM = 0.325f;
    c.muLong = 1.5f;
    c.staticDriveFrac = 0.58f;
    c.dfRearFrac = 0.52f;
    c.gearRatios = {2.58f, 1.90f, 1.51f, 1.26f, 1.08f, 0.94f};
    c.finalDrive = 3.10f;
    c.clutchCapNm = 700.0f;
    c.clutchViscNm = 150.0f;
    c.cdA = 1.00f;
    c.clA = 2.90f;                  // roughly its own weight in downforce at ~250 km/h
    c.crr = 0.014f;
    c.wheelbase = 2.90f;
    c.trackF = 1.60f;
    c.trackR = 1.55f;
    c.tireWidthF = 0.28f;
    c.tireWidthR = 0.31f;
    c.suspInnerF = 0.35f;
    c.suspInnerR = 0.35f;
    c.engineMountX = -1.05f;
    c.engineMountY = 0.30f;
    c.aeroFrontX = 2.05f;           // splitter
    c.aeroFrontY = 0.10f;
    c.aeroRearX = -2.15f;           // rear wing
    c.aeroRearY = 0.97f;
    return c;
}
