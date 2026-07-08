// Headless simulation check, run with: engine_sim --selftest
// Exercises both engine configs and the FE2 car without any window/GL so the
// physics can be verified from a terminal (and proves the sims have no
// rendering dependencies).
#include "car_sim.h"
#include "engine_sim.h"
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++failures;
}

void runFor(EngineSim& sim, double seconds, double dt = 1.0 / 120.0) {
    for (double t = 0; t < seconds; t += dt) sim.update(dt);
}

// Watch cylinders cross TDC-fire and record the order they ignite in.
std::vector<int> observeFiringOrder(EngineSim& sim, int events) {
    int n = sim.config().cylinders;
    std::vector<float> prev(n);
    for (int i = 0; i < n; ++i) prev[i] = sim.cylinders()[i].cycleDeg;
    std::vector<int> order;
    double guard = 0;
    while ((int)order.size() < events && guard < 30.0) {
        sim.update(0.001);
        guard += 0.001;
        for (int i = 0; i < n; ++i) {
            float cyc = sim.cylinders()[i].cycleDeg;
            if (cyc < prev[i] - 360.0f) order.push_back(i + 1);
            prev[i] = cyc;
        }
    }
    return order;
}

bool matchesFiringOrder(const std::vector<int>& observed, const std::vector<int>& expected) {
    if (observed.size() < expected.size() * 2) return false;
    // Find where the expected sequence starts in the observed stream, then verify
    // every following event continues the cycle.
    int n = (int)expected.size();
    int start = -1;
    for (int k = 0; k < n; ++k)
        if (expected[k] == observed[0]) { start = k; break; }
    if (start < 0) return false;
    for (size_t j = 0; j < observed.size(); ++j)
        if (observed[j] != expected[(start + j) % n]) return false;
    return true;
}

void testEngine(const EngineConfig& cfg) {
    std::printf("\n=== %s ===\n", cfg.name.c_str());
    EngineSim sim;
    sim.reset(cfg);
    sim.fuelBurnScale = 20.0f;
    sim.throttle = 0.0f;
    sim.load = 0.15f;

    // Starts and settles at idle.
    runFor(sim, 6.0);
    std::printf("  idle rpm: %.0f (target %.0f)\n", sim.rpm(), cfg.idleRpm);
    check(sim.rpm() > cfg.idleRpm * 0.6 && sim.rpm() < cfg.idleRpm * 1.6, "settles near idle");

    // Fires in the configured order, evenly spaced.
    std::vector<int> observed = observeFiringOrder(sim, cfg.cylinders * 3);
    std::printf("  observed ignition sequence:");
    for (int c : observed) std::printf(" %d", c);
    std::printf("\n");
    check(matchesFiringOrder(observed, cfg.firingOrder), "firing order matches config");

    // Revs out under throttle.
    float fuelBefore = sim.fuelLiters();
    float tempBefore = sim.coolantTempC();
    sim.throttle = 1.0f;
    sim.load = 0.25f;
    runFor(sim, 6.0);
    std::printf("  WOT rpm: %.0f, boost %.1f psi, temp %.0f C\n",
                sim.rpm(), sim.boostPsi(), sim.coolantTempC());
    check(sim.rpm() > cfg.redlineRpm * 0.85, "reaches high rpm at full throttle");
    if (cfg.hasTurbo)
        check(sim.boostPsi() > cfg.maxBoostPsi * 0.5f, "turbo builds boost at high rpm");
    else
        check(sim.boostPsi() == 0.0f, "no boost on NA engine");
    check(sim.coolantTempC() > tempBefore, "temperature rises under load");
    check(sim.fuelLiters() < fuelBefore, "fuel depletes");

    // Turbo lag: from low rpm, boost should NOT be instant.
    if (cfg.hasTurbo) {
        sim.reset(cfg);
        sim.throttle = 0.0f;
        runFor(sim, 4.0);
        sim.throttle = 1.0f;
        sim.load = 0.6f; // hold rpm down so we can see the spool
        sim.update(0.15);
        float early = sim.boostPsi();
        runFor(sim, 4.0);
        std::printf("  boost 0.15s after WOT: %.2f psi, after 4s: %.2f psi\n", early, sim.boostPsi());
        check(early < cfg.maxBoostPsi * 0.25f, "boost lags right after throttle opens");
        check(sim.boostPsi() > early + 1.0f, "boost builds as revs climb");
    }

    // Sustained hard running overheats; backing off recovers.
    sim.throttle = 1.0f;
    sim.load = 0.8f;
    runFor(sim, 75.0);
    float hot = sim.coolantTempC();
    std::printf("  temp after 75s hard load: %.0f C (overheat >= %.0f)\n", hot, EngineSim::overheatTempC);
    check(hot >= EngineSim::warnTempC, "sustained load overheats the engine");
    sim.throttle = 0.0f;
    sim.load = 0.1f;
    runFor(sim, 20.0);
    std::printf("  temp after 20s cool-down: %.0f C\n", sim.coolantTempC());
    check(sim.coolantTempC() < hot, "cools back down at idle");

    // Ignition off kills it.
    sim.ignition = false;
    runFor(sim, 5.0);
    check(sim.rpm() < 100.0, "stops with ignition off");
    sim.ignition = true;
    runFor(sim, 5.0);
    check(sim.rpm() > cfg.idleRpm * 0.6, "restarts via starter");
}

void runCarFor(CarSim& car, double seconds, bool autoShift, double dt = 1.0 / 240.0) {
    const EngineConfig& eng = car.config().engine;
    for (double t = 0; t < seconds; t += dt) {
        if (autoShift && car.gear() > 0 && car.gear() < (int)car.config().gearRatios.size() &&
            !car.shiftCutActive() && car.engine().rpm() > eng.redlineRpm * 0.97)
            car.shiftUp();
        car.update(dt);
    }
}

void testCar(const CarConfig& cfg, double topSpeedLo, double topSpeedHi) {
    std::printf("\n=== %s ===\n", cfg.name.c_str());
    CarSim car;
    car.reset(cfg);
    car.engine().fuelBurnScale = 20.0f;

    // Neutral: engine idles, car stays put.
    runCarFor(car, 5.0, false);
    std::printf("  neutral: rpm %.0f, speed %.1f m/s\n", car.engine().rpm(), car.speedMS());
    check(car.engine().rpm() > cfg.engine.idleRpm * 0.6, "engine idles in neutral");
    check(car.speedMS() < 0.1, "car stationary in neutral");

    // Standing start, full throttle, shifting at redline.
    float fuelBefore = car.engine().fuelLiters();
    float tempBefore = car.engine().coolantTempC();
    car.shiftUp();          // into 1st
    car.throttle = 1.0f;
    bool sawSpin = false;
    double vMax = 0;
    float boostMax = 0;
    const EngineConfig& eng = cfg.engine;
    for (double t = 0; t < 45.0; t += 1.0 / 240.0) {
        if (car.gear() > 0 && car.gear() < (int)cfg.gearRatios.size() &&
            !car.shiftCutActive() && car.engine().rpm() > eng.redlineRpm * 0.97)
            car.shiftUp();
        car.update(1.0 / 240.0);
        sawSpin = sawSpin || car.wheelSpin();
        if (car.speedMS() > vMax) vMax = car.speedMS();
        if (car.engine().boostPsi() > boostMax) boostMax = car.engine().boostPsi();
    }
    std::printf("  0-60 mph: %.2f s, top speed %.1f m/s (%.0f mph), gear %d, temp %.0f C\n",
                car.lastZeroSixty(), vMax, vMax * 2.23694, car.gear(), car.engine().coolantTempC());
    std::printf("  downforce at %.0f m/s: %.0f N front / %.0f N rear, drag %.0f N\n",
                car.speedMS(), car.downforceFrontN(), car.downforceRearN(), car.dragN());
    check(car.lastZeroSixty() > 2.0f && car.lastZeroSixty() < 8.0f, "0-60 mph in a sane 2-8 s");
    check(vMax > topSpeedLo && vMax < topSpeedHi, "top speed in the expected window");
    check(car.gear() == (int)cfg.gearRatios.size(), "reaches top gear");
    check(sawSpin, "wheelspin on launch");
    check(car.engine().fuelLiters() < fuelBefore, "burns fuel");
    check(car.engine().coolantTempC() > tempBefore, "engine heats up on a long pull");
    check(car.downforceN() > 0.2f * cfg.massKg * 9.81f, "meaningful downforce at speed");
    if (eng.hasTurbo)
        check(boostMax > eng.maxBoostPsi * 0.6f, "turbos make boost in the car");

    // Lift off: engine braking decelerates the car without the brakes.
    car.throttle = 0.0f;
    double vLift = car.speedMS();
    runCarFor(car, 3.0, false);
    std::printf("  coast-down: %.1f -> %.1f m/s (no brakes)\n", vLift, car.speedMS());
    check(car.speedMS() < vLift - 3.0, "drag + engine braking slow the car");

    // Full braking: strong deceleration down to a stop, discs heating up.
    double vBrake = car.speedMS();
    float brakeTempBefore = car.brakeTempC();
    double tStop = 0;
    car.brake = 1.0f;
    while (car.speedMS() > 0.3 && tStop < 15.0) {
        car.update(1.0 / 240.0);
        tStop += 1.0 / 240.0;
    }
    double avgDecel = (vBrake - 0.3) / tStop / 9.81;
    std::printf("  braking: %.1f m/s -> stop in %.2f s (avg %.2f g), disc %.0f -> %.0f C\n",
                vBrake, tStop, avgDecel, brakeTempBefore, car.brakeTempC());
    check(avgDecel > 1.0, "braking averages over 1 g");
    check(car.speedMS() <= 0.3, "comes to a stop");
    check(car.brakeTempC() > brakeTempBefore + 30.0f, "brake discs heat up under braking");

    // Downshift protection: in top gear at speed, a downshift that would
    // over-rev must be refused.
    car.brake = 0.0f;
    car.throttle = 1.0f;
    runCarFor(car, 20.0, true);
    if (car.gear() == (int)cfg.gearRatios.size()) {
        int before = car.gear();
        double rpmNow = car.engine().rpm();
        car.shiftDown();
        bool blocked = car.gear() == before;
        std::printf("  downshift at %.0f rpm in gear %d: %s\n", rpmNow, before,
                    blocked ? "blocked" : "allowed");
        check(blocked || car.engine().rpm() < eng.redlineRpm * 1.05, "no over-rev on downshift");
    }
    car.throttle = 0.0f;
}

} // namespace

int runSelftest() {
    std::printf("engine_sim selftest\n");
    testEngine(makeV6TwinTurbo35());
    testEngine(makeMazdaMZR20());
    testCar(makeFE2(), 52.0, 72.0);    // ~115-160 mph
    testCar(makeLMP3(), 65.0, 82.0);   // ~145-183 mph
    std::printf("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
