#include "car_visual.h"
#include "palette.h"
#include <cmath>

namespace {

// Terminal look: the whole machine (chassis, wings, suspension, wheels, grid)
// is WHITE. Heat is red (brake discs), airflow is blue (streamlines, shaded by
// local air speed), and force vectors are HUD overlays (green downforce, amber
// drag). The live engine embedded in the bay carries its own heat/flow colors.

// One body cross-section: a rectangle in the y-z plane.
struct Station {
    float x, halfW, yBot, yTop;
};

void drawStations(LineBatch& lb, const Station* st, int n, Vec3 color) {
    for (int s = 0; s < n; ++s) {
        Vec3 c[4] = {{st[s].x, st[s].yBot, -st[s].halfW}, {st[s].x, st[s].yBot, st[s].halfW},
                     {st[s].x, st[s].yTop, st[s].halfW}, {st[s].x, st[s].yTop, -st[s].halfW}};
        for (int e = 0; e < 4; ++e) lb.line(c[e], c[(e + 1) % 4], color);
        if (s > 0) {
            Vec3 p[4] = {{st[s-1].x, st[s-1].yBot, -st[s-1].halfW}, {st[s-1].x, st[s-1].yBot, st[s-1].halfW},
                         {st[s-1].x, st[s-1].yTop, st[s-1].halfW}, {st[s-1].x, st[s-1].yTop, -st[s-1].halfW}};
            for (int e = 0; e < 4; ++e) lb.line(p[e], c[e], color);
        }
    }
}

void drawWheel(LineBatch& lb, Vec3 center, float radius, float width, float spinDeg,
               Vec3 discCol, Vec3 tireCol) {
    Vec3 axis{0, 0, 1};
    lb.tube(center - axis * (width * 0.5f), axis, radius, width, 16, 4, tireCol);

    // Rim + spokes on the outboard face (rolling forward = negative math angle).
    float outSign = center.z > 0 ? 1.0f : -1.0f;
    Vec3 face = center + axis * (outSign * width * 0.5f);
    Vec3 u{1, 0, 0}, v{0, 1, 0};
    lb.circle(face, u, v, radius * 0.55f, 12, pal::WHITE);
    for (int k = 0; k < 4; ++k) {
        float a = -degToRad(spinDeg) + (float)k * 0.5f * PI_F;
        lb.line(face, face + (u * std::cos(a) + v * std::sin(a)) * radius * 0.55f, pal::WHITE);
    }

    // Brake disc on the inboard side: white metal when cool, glowing red -> orange
    // as it heats under braking.
    Vec3 disc = center - axis * (outSign * width * 0.5f * 0.6f);
    lb.circle(disc, u, v, radius * 0.42f, 12, discCol);
}

void drawCorner(LineBatch& lb, float xw, float zw, float zInner, float wheelWidth) {
    float side = zw > 0 ? 1.0f : -1.0f;
    float zIn = zInner * side;                    // chassis pickup side
    float zUp = zw - side * (wheelWidth * 0.55f); // upright at the wheel's inner face

    lb.line({xw, 0.14f, zUp}, {xw, 0.40f, zUp}, pal::WHITE);
    lb.line({xw - 0.30f, 0.38f, zIn}, {xw, 0.40f, zUp}, pal::WHITE);
    lb.line({xw + 0.24f, 0.38f, zIn}, {xw, 0.40f, zUp}, pal::WHITE);
    lb.line({xw - 0.30f, 0.12f, zIn}, {xw, 0.14f, zUp}, pal::WHITE);
    lb.line({xw + 0.24f, 0.12f, zIn}, {xw, 0.14f, zUp}, pal::WHITE);
    lb.line({xw, 0.16f, zUp}, {xw - 0.10f, 0.46f, zIn}, pal::WHITE);
}

// Vertical arrow pressing down: tail above, head at the tip. Length ~ force.
void arrowDown(LineBatch& lb, Vec3 tip, float len, Vec3 col) {
    Vec3 tail = tip + Vec3{0, len, 0};
    lb.line(tail, tip, col);
    lb.line(tip, tip + Vec3{0.06f, 0.09f, 0}, col);
    lb.line(tip, tip + Vec3{-0.06f, 0.09f, 0}, col);
    lb.line(tip, tip + Vec3{0, 0.09f, 0.06f}, col);
    lb.line(tip, tip + Vec3{0, 0.09f, -0.06f}, col);
}

// Horizontal arrow pointing rearward (-x): drag pulling the car back.
void arrowBack(LineBatch& lb, Vec3 tip, float len, Vec3 col) {
    Vec3 tail = tip + Vec3{len, 0, 0};
    lb.line(tail, tip, col);
    lb.line(tip, tip + Vec3{0.09f, 0.06f, 0}, col);
    lb.line(tip, tip + Vec3{0.09f, -0.06f, 0}, col);
    lb.line(tip, tip + Vec3{0.09f, 0, 0.06f}, col);
    lb.line(tip, tip + Vec3{0.09f, 0, -0.06f}, col);
}

// Streamline: green dashes that slide backward as `travel` grows, so the air
// looks like it's flowing over the car. Dense duty cycle so the flow reads
// clearly as a set of moving streaks.
void streamline(LineBatch& lb, const std::vector<Vec3>& pts, float travel, Vec3 col) {
    const float on = 0.28f, cycle = 0.44f, step = 0.045f;
    float s = 0.0f;
    for (size_t i = 1; i < pts.size(); ++i) {
        Vec3 a = pts[i - 1], b = pts[i];
        float segLen = length(b - a);
        if (segLen < 1e-5f) continue;
        Vec3 dir = (b - a) * (1.0f / segLen);
        for (float t = 0.0f; t < segLen; t += step) {
            float t2 = std::fmin(t + step, segLen);
            float phase = std::fmod(std::fmod(s + t - travel, cycle) + cycle, cycle);
            if (phase < on) lb.line(a + dir * t, a + dir * t2, col);
        }
        s += segLen;
    }
}

// ---- FE2-style open-wheel body ----
void drawOpenWheelBody(LineBatch& lb) {
    const Station st[] = {
        {2.15f, 0.06f, 0.15f, 0.24f},  // nose tip
        {1.35f, 0.16f, 0.06f, 0.34f},
        {0.55f, 0.30f, 0.04f, 0.52f},  // cockpit front
        {-0.35f, 0.30f, 0.04f, 0.58f}, // cockpit rear
        {-0.95f, 0.20f, 0.06f, 0.45f}, // engine cover
        {-1.60f, 0.10f, 0.10f, 0.32f}, // gearbox tail
    };
    drawStations(lb, st, (int)(sizeof(st) / sizeof(st[0])), pal::WHITE);

    // Cockpit opening + driver helmet.
    lb.line({0.55f, 0.52f, -0.22f}, {-0.35f, 0.58f, -0.22f}, pal::WHITE);
    lb.line({0.55f, 0.52f, 0.22f}, {-0.35f, 0.58f, 0.22f}, pal::WHITE);
    lb.line({0.55f, 0.52f, -0.22f}, {0.55f, 0.52f, 0.22f}, pal::WHITE);
    Vec3 helm{0.02f, 0.63f, 0};
    lb.circle(helm, {1, 0, 0}, {0, 1, 0}, 0.13f, 12, pal::WHITE);
    lb.circle(helm, {0, 0, 1}, {0, 1, 0}, 0.13f, 12, pal::WHITE);

    // Roll hoop and braces.
    std::vector<Vec3> hoop;
    for (int k = 0; k <= 12; ++k) {
        float a = (float)k / 12.0f * PI_F;
        hoop.push_back({-0.32f, 0.58f + 0.37f * std::sin(a), 0.30f * std::cos(a)});
    }
    lb.polyline(hoop, pal::WHITE);
    lb.line({-0.32f, 0.92f, 0.06f}, {-1.00f, 0.45f, 0.10f}, pal::WHITE);
    lb.line({-0.32f, 0.92f, -0.06f}, {-1.00f, 0.45f, -0.10f}, pal::WHITE);

    // Wings + endplates (part of the machine, so white).
    lb.box({1.95f, 0.09f, 0}, {0.14f, 0.02f, 0.68f}, pal::WHITE);
    lb.box({1.95f, 0.15f, 0.68f}, {0.16f, 0.09f, 0.004f}, pal::WHITE);
    lb.box({1.95f, 0.15f, -0.68f}, {0.16f, 0.09f, 0.004f}, pal::WHITE);
    lb.box({-1.62f, 0.78f, 0}, {0.14f, 0.02f, 0.50f}, pal::WHITE);
    lb.box({-1.74f, 0.87f, 0}, {0.07f, 0.012f, 0.50f}, pal::WHITE);
    lb.box({-1.66f, 0.80f, 0.50f}, {0.20f, 0.14f, 0.004f}, pal::WHITE);
    lb.box({-1.66f, 0.80f, -0.50f}, {0.20f, 0.14f, 0.004f}, pal::WHITE);
    lb.line({-1.55f, 0.32f, 0.14f}, {-1.62f, 0.76f, 0.14f}, pal::WHITE);
    lb.line({-1.55f, 0.32f, -0.14f}, {-1.62f, 0.76f, -0.14f}, pal::WHITE);
}

// ---- LMP3-style closed prototype body ----
void drawPrototypeBody(LineBatch& lb) {
    const Station st[] = {
        {2.35f, 0.18f, 0.08f, 0.18f},  // nose
        {1.85f, 0.60f, 0.04f, 0.35f},
        {1.45f, 0.88f, 0.04f, 0.66f},  // front fenders
        {0.75f, 0.85f, 0.04f, 0.60f},  // cockpit front
        {0.05f, 0.78f, 0.04f, 0.58f},
        {-0.70f, 0.80f, 0.04f, 0.55f}, // engine bay
        {-1.45f, 0.88f, 0.04f, 0.68f}, // rear fenders
        {-2.05f, 0.70f, 0.10f, 0.45f}, // tail
    };
    drawStations(lb, st, (int)(sizeof(st) / sizeof(st[0])), pal::WHITE);

    // Canopy: center spine, two side rails, cross hoops.
    std::vector<Vec3> spine = {{1.00f, 0.58f, 0}, {0.55f, 0.88f, 0}, {0.05f, 1.02f, 0},
                               {-0.50f, 0.96f, 0}, {-0.85f, 0.62f, 0}};
    lb.polyline(spine, pal::WHITE);
    for (float sz : {-0.35f, 0.35f}) {
        std::vector<Vec3> rail = {{1.00f, 0.58f, sz}, {0.50f, 0.80f, sz}, {0.00f, 0.88f, sz},
                                  {-0.50f, 0.84f, sz}, {-0.85f, 0.60f, sz}};
        lb.polyline(rail, pal::WHITE);
    }
    for (int k = 0; k < 3; ++k) {
        float xs[3] = {0.50f, 0.02f, -0.48f};
        float ys[3] = {0.82f, 0.90f, 0.86f};
        float yc[3] = {0.88f, 1.02f, 0.96f};
        lb.line({xs[k], ys[k], -0.35f}, {xs[k], yc[k], 0}, pal::WHITE);
        lb.line({xs[k], yc[k], 0}, {xs[k], ys[k], 0.35f}, pal::WHITE);
    }

    // Shark fin from the canopy back to the tail.
    lb.polyline({{-0.70f, 0.90f, 0}, {-2.02f, 0.80f, 0}, {-2.02f, 0.42f, 0}}, pal::WHITE);

    // Front splitter, rear wing + endplates + swan-neck struts, diffuser.
    lb.box({2.05f, 0.06f, 0}, {0.25f, 0.015f, 0.75f}, pal::WHITE);
    lb.box({-2.15f, 0.95f, 0}, {0.18f, 0.025f, 0.85f}, pal::WHITE);
    lb.box({-2.20f, 0.97f, 0.85f}, {0.25f, 0.18f, 0.004f}, pal::WHITE);
    lb.box({-2.20f, 0.97f, -0.85f}, {0.25f, 0.18f, 0.004f}, pal::WHITE);
    lb.line({-1.90f, 0.45f, 0.25f}, {-2.10f, 0.92f, 0.25f}, pal::WHITE);
    lb.line({-1.90f, 0.45f, -0.25f}, {-2.10f, 0.92f, -0.25f}, pal::WHITE);
    for (float dz : {-0.60f, -0.20f, 0.20f, 0.60f})
        lb.line({-1.70f, 0.05f, dz}, {-2.25f, 0.32f, dz * 1.15f}, pal::WHITE);
    lb.line({-2.25f, 0.32f, -0.69f}, {-2.25f, 0.32f, 0.69f}, pal::WHITE);
}

} // namespace

float carViewRadius(const CarConfig& cfg) {
    return cfg.wheelbase * 0.95f + (cfg.bodyStyle == BodyStyle::Prototype ? 0.55f : 0.10f);
}

void buildCarWireframe(LineBatch& lb, const CarSim& car, std::vector<CylinderLabel>& labels) {
    const CarConfig& cfg = car.config();
    labels.clear();

    // ---- Scrolling road: white grid, every 5th line bright, the rest dim. ----
    float step = 1.0f;
    float offset = -(float)std::fmod(car.odometerM(), (double)step);
    int major = (int)std::fmod(car.odometerM(), 5.0);
    for (int k = -12; k <= 12; ++k) {
        float x = (float)k * step + offset;
        bool isMajor = (((k + major) % 5) + 5) % 5 == 0;
        lb.line({x, 0, -5.0f}, {x, 0, 5.0f}, isMajor ? pal::WHITE : pal::DIM);
    }
    for (int k = -5; k <= 5; ++k)
        lb.line({-12.0f, 0, (float)k}, {12.0f, 0, (float)k}, pal::DIM);

    // ---- Body. ----
    if (cfg.bodyStyle == BodyStyle::Prototype) drawPrototypeBody(lb);
    else drawOpenWheelBody(lb);

    // ---- Wheels, suspension, driveshafts. ----
    float xF = cfg.wheelbase * 0.5f, xR = -cfg.wheelbase * 0.5f;
    float rT = cfg.tireRadiusM;
    // Brake discs turn red the moment the pedal is applied.
    Vec3 discCol = car.brake > 0.04f ? pal::RED : pal::WHITE;
    Vec3 rearCol = car.wheelSpin() ? pal::ORANGE : pal::WHITE;

    drawWheel(lb, {xF, rT, cfg.trackF * 0.5f}, rT, cfg.tireWidthF, car.frontWheelAngleDeg(), discCol, pal::WHITE);
    drawWheel(lb, {xF, rT, -cfg.trackF * 0.5f}, rT, cfg.tireWidthF, car.frontWheelAngleDeg(), discCol, pal::WHITE);
    drawWheel(lb, {xR, rT, cfg.trackR * 0.5f}, rT, cfg.tireWidthR, car.rearWheelAngleDeg(), discCol, rearCol);
    drawWheel(lb, {xR, rT, -cfg.trackR * 0.5f}, rT, cfg.tireWidthR, car.rearWheelAngleDeg(), discCol, rearCol);

    drawCorner(lb, xF, cfg.trackF * 0.5f, cfg.suspInnerF, cfg.tireWidthF);
    drawCorner(lb, xF, -cfg.trackF * 0.5f, cfg.suspInnerF, cfg.tireWidthF);
    drawCorner(lb, xR, cfg.trackR * 0.5f, cfg.suspInnerR, cfg.tireWidthR);
    drawCorner(lb, xR, -cfg.trackR * 0.5f, cfg.suspInnerR, cfg.tireWidthR);

    lb.line({xR, rT, 0.10f}, {xR, rT, cfg.trackR * 0.5f - cfg.tireWidthR * 0.55f}, pal::WHITE);
    lb.line({xR, rT, -0.10f}, {xR, rT, -(cfg.trackR * 0.5f - cfg.tireWidthR * 0.55f)}, pal::WHITE);

    // ---- The live engine, mounted longitudinally behind the cockpit. ----
    // Engine local frame: crank along +z (flywheel at +z), cylinders up.
    // Map: local z -> car -x (flywheel toward the gearbox), local x -> car left.
    Vec3 bx{0, 0, 1}, by{0, 1, 0}, bz{-1, 0, 0}, origin{cfg.engineMountX, cfg.engineMountY, 0};
    lb.setTransform(bx, by, bz, origin);
    std::vector<CylinderLabel> engineLabels;
    buildEngineWireframe(lb, car.engine(), engineLabels, /*drawGround=*/false);
    lb.clearTransform();
    for (const auto& el : engineLabels) {
        Vec3 p = el.worldPos;
        labels.push_back({bx * p.x + by * p.y + bz * p.z + origin, el.number});
    }

    // Input shaft from the flywheel back to the gearbox at the rear axle.
    lb.line({cfg.engineMountX - 0.34f, cfg.engineMountY, 0}, {xR - 0.10f, rT, 0}, pal::WHITE);

    // ---- Aerodynamics: downforce arrows (light blue), drag arrow (orange),
    //      airflow streamlines (green). ----
    float dfF = car.downforceFrontN(), dfR = car.downforceRearN(), drag = car.dragN();
    auto arrowLen = [](float force) { return 0.18f + std::fmin(force / 4500.0f, 1.0f); };
    if (dfF > 30.0f)
        arrowDown(lb, {cfg.aeroFrontX, cfg.aeroFrontY + 0.04f, 0}, arrowLen(dfF), pal::CYAN);
    if (dfR > 30.0f)
        arrowDown(lb, {cfg.aeroRearX, cfg.aeroRearY + 0.05f, 0}, arrowLen(dfR), pal::CYAN);
    if (drag > 30.0f) {
        float tailX = cfg.bodyStyle == BodyStyle::Prototype ? -2.45f : -1.95f;
        arrowBack(lb, {tailX - arrowLen(drag), 0.45f, 0}, arrowLen(drag), pal::ORANGE);
    }

    // Streamlines: many green paths across the width and height of the flow so
    // the air is clearly visible. They only appear once the car is moving.
    if (car.speedMS() > 2.0) {
        float travel = (float)car.odometerM();
        Vec3 g = pal::GREEN;
        if (cfg.bodyStyle == BodyStyle::Prototype) {
            // Flow up and over the body at several widths.
            for (float sz : {-0.75f, -0.45f, -0.15f, 0.15f, 0.45f, 0.75f})
                streamline(lb, {{3.1f, 0.26f, sz}, {2.0f, 0.40f, sz}, {1.2f, 0.66f, sz},
                                {0.1f, 1.08f, sz}, {-0.7f, 1.04f, sz}, {-1.5f, 0.96f, sz},
                                {-2.15f, 1.10f, sz}, {-3.2f, 1.02f, sz}}, travel, g);
            // Flow around the flanks / over the fenders.
            for (float sz : {-0.9f, 0.9f})
                streamline(lb, {{3.0f, 0.30f, sz}, {1.45f, 0.55f, sz}, {0.3f, 0.60f, sz},
                                {-1.45f, 0.62f, sz}, {-2.2f, 0.70f, sz}, {-3.1f, 0.66f, sz}}, travel, g);
            // Underfloor flow feeding the diffuser.
            for (float sz : {-0.5f, -0.2f, 0.2f, 0.5f})
                streamline(lb, {{2.6f, 0.05f, sz}, {-1.65f, 0.05f, sz}, {-2.45f, 0.40f, sz * 1.2f},
                                {-3.2f, 0.5f, sz * 1.2f}}, travel, g);
        } else {
            for (float sz : {-0.6f, -0.3f, 0.0f, 0.3f, 0.6f})
                streamline(lb, {{2.9f, 0.32f, sz}, {1.9f, 0.42f, sz}, {0.8f, 0.72f, sz},
                                {0.0f, 0.86f, sz}, {-0.8f, 0.90f, sz}, {-1.68f, 1.02f, sz},
                                {-2.7f, 0.96f, sz}}, travel, g);
            for (float sz : {-0.85f, 0.85f})
                streamline(lb, {{2.9f, 0.26f, sz}, {2.1f, 0.30f, sz}, {0.5f, 0.50f, sz},
                                {-0.9f, 0.55f, sz}, {-1.68f, 0.70f, sz}, {-2.7f, 0.66f, sz}}, travel, g);
            for (float sz : {-0.4f, -0.15f, 0.15f, 0.4f})
                streamline(lb, {{2.6f, 0.05f, sz}, {-1.5f, 0.05f, sz}, {-2.1f, 0.22f, sz * 1.2f},
                                {-3.0f, 0.30f, sz * 1.2f}}, travel, g);
        }
    }
}
