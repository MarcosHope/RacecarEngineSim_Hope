// Data-driven engine definitions. The simulation and the renderer read everything
// they need from this struct — nothing about a specific engine is hardcoded elsewhere.
#pragma once
#include <string>
#include <vector>

enum class EngineLayout { Inline, Vee };

struct EngineConfig {
    std::string name;

    // Layout
    EngineLayout layout = EngineLayout::Inline;
    int cylinders = 4;
    float vAngleDeg = 0.0f;          // full included angle between banks (Vee only)
    std::vector<int> firingOrder;    // 1-based cylinder numbers, e.g. {1,3,4,2}
                                     // Vee numbering: cylinders 1..n/2 = bank A, n/2+1..n = bank B

    // Geometry (drives both kinematics and the wireframe)
    float displacementL = 2.0f;
    float boreMM = 87.5f;
    float strokeMM = 83.1f;
    float rodLengthMM = 146.0f;

    // Performance
    float idleRpm = 750.0f;
    float redlineRpm = 6500.0f;
    float peakTorqueNm = 190.0f;     // naturally-aspirated torque (before any boost multiplier)
    float peakTorqueRpm = 4000.0f;
    float crankInertia = 0.18f;      // kg*m^2, crank + flywheel + accessories

    // Turbocharging
    bool hasTurbo = false;
    float maxBoostPsi = 0.0f;
    float boostTorqueGain = 0.0f;    // extra torque fraction at full boost (0.75 => +75%)

    // Fuel
    float tankLiters = 50.0f;
};

// 3.5 L twin-turbo V6, 60-degree banks (EcoBoost-style).
// Bank A = cylinders 1-2-3, bank B = cylinders 4-5-6; even fire every 120 degrees.
inline EngineConfig makeV6TwinTurbo35() {
    EngineConfig c;
    c.name          = "3.5L Twin-Turbo V6 (60 deg)";
    c.layout        = EngineLayout::Vee;
    c.cylinders     = 6;
    c.vAngleDeg     = 60.0f;
    c.firingOrder   = {1, 4, 2, 5, 3, 6};
    c.displacementL = 3.5f;
    c.boreMM        = 92.5f;
    c.strokeMM      = 86.6f;
    c.rodLengthMM   = 157.0f;
    c.idleRpm       = 650.0f;
    c.redlineRpm    = 6500.0f;
    c.peakTorqueNm  = 380.0f;        // NA baseline; ~665 Nm with full boost
    c.peakTorqueRpm = 3500.0f;
    c.crankInertia  = 0.30f;
    c.hasTurbo      = true;
    c.maxBoostPsi   = 16.0f;
    c.boostTorqueGain = 0.75f;
    c.tankLiters    = 64.0f;
    return c;
}

// Naturally aspirated 2.0 L Mazda MZR inline-four.
inline EngineConfig makeMazdaMZR20() {
    EngineConfig c;
    c.name          = "2.0L Mazda MZR Inline-4 (NA)";
    c.layout        = EngineLayout::Inline;
    c.cylinders     = 4;
    c.vAngleDeg     = 0.0f;
    c.firingOrder   = {1, 3, 4, 2};
    c.displacementL = 2.0f;
    c.boreMM        = 87.5f;
    c.strokeMM      = 83.1f;
    c.rodLengthMM   = 146.0f;
    c.idleRpm       = 750.0f;
    c.redlineRpm    = 6700.0f;
    c.peakTorqueNm  = 187.0f;
    c.peakTorqueRpm = 4500.0f;
    c.crankInertia  = 0.16f;
    c.hasTurbo      = false;
    c.tankLiters    = 55.0f;
    return c;
}
