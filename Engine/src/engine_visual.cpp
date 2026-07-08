#include "engine_visual.h"
#include "palette.h"
#include <cmath>

namespace {

// Hard-color scheme: structure is white; pistons carry the stroke color;
// valves and turbo wheels flip color when active instead of fading.

// Per-cylinder placement derived from the config.
struct CylPlacement {
    float bankRad; // bank lean angle from vertical (0 = upright)
    float z;       // position along the crank axis
};

// Rotate a 2D point so that local +Y maps onto the bank axis.
Vec3 bankRot(float x, float y, float bankRad, float z) {
    float c = std::cos(bankRad), s = std::sin(bankRad);
    return {x * c + y * s, -x * s + y * c, z};
}

struct EngineDims {
    float bore, crankR, rodL, spacing, deckTravel, zHalf;
};

EngineDims dims(const EngineConfig& cfg) {
    EngineDims d;
    d.bore = cfg.boreMM * 0.001f;
    d.crankR = cfg.strokeMM * 0.001f * 0.5f;
    d.rodL = cfg.rodLengthMM * 0.001f;
    d.spacing = d.bore * 1.35f;
    d.deckTravel = d.crankR + d.rodL + 0.39f * d.bore;
    if (cfg.layout == EngineLayout::Vee) {
        int half = cfg.cylinders / 2;
        d.zHalf = (half - 1) * 0.5f * d.spacing * 1.15f + 0.9f * d.spacing;
    } else {
        d.zHalf = (cfg.cylinders - 1) * 0.5f * d.spacing + 0.8f * d.spacing;
    }
    return d;
}

CylPlacement placement(const EngineConfig& cfg, const EngineDims& d, int i) {
    CylPlacement p;
    if (cfg.layout == EngineLayout::Vee) {
        int half = cfg.cylinders / 2;
        bool bankB = i >= half;
        int j = i % half;
        p.bankRad = degToRad(cfg.vAngleDeg * 0.5f) * (bankB ? 1.0f : -1.0f);
        p.z = (j - (half - 1) * 0.5f) * d.spacing * 1.15f + (bankB ? 0.22f : -0.22f) * d.spacing;
    } else {
        p.bankRad = 0.0f;
        p.z = (i - (cfg.cylinders - 1) * 0.5f) * d.spacing;
    }
    return p;
}

void drawTurbo(LineBatch& lb, const EngineDims& d, float side, float boostFrac, float spinDeg) {
    float b = d.bore;
    Vec3 c{side * (d.deckTravel * 0.55f + 0.9f * b), d.deckTravel * 0.5f, 0.0f};
    Vec3 u{1, 0, 0}, v{0, 1, 0};
    Vec3 turbC = c + Vec3{0, 0, 0.55f * b};   // turbine (exhaust-driven) wheel
    Vec3 compC = c - Vec3{0, 0, 0.55f * b};   // compressor wheel

    // Turbine runs on hot exhaust (red on boost); compressor moves cool intake
    // air (blue on boost). Both idle white until the turbos are working.
    bool onBoost = boostFrac > 0.30f;
    Vec3 turbCol = onBoost ? pal::RED : pal::WHITE;
    Vec3 compCol = onBoost ? pal::BLUE : pal::WHITE;

    // Volute scroll around the turbine, wheels, spokes, connecting shaft.
    std::vector<Vec3> scroll;
    for (int k = 0; k <= 36; ++k) {
        float a = (float)k / 36.0f * 1.5f * 2.0f * PI_F;
        float rad = 0.58f * b - 0.15f * b * ((float)k / 36.0f);
        scroll.push_back(turbC + (u * std::cos(a) + v * std::sin(a)) * rad);
    }
    lb.polyline(scroll, turbCol);
    lb.circle(compC, u, v, 0.46f * b, 20, compCol);
    lb.line(turbC, compC, pal::WHITE);

    for (int w = 0; w < 2; ++w) {
        Vec3 wc = w == 0 ? turbC : compC;
        Vec3 wcol = w == 0 ? turbCol : compCol;
        lb.circle(wc, u, v, 0.30f * b, 16, wcol);
        for (int k = 0; k < 5; ++k) {
            float a = degToRad(spinDeg * (w == 0 ? 1.0f : -1.0f)) + (float)k / 5.0f * 2.0f * PI_F;
            lb.line(wc, wc + (u * std::cos(a) + v * std::sin(a)) * 0.30f * b, wcol);
        }
    }

    // Exhaust feed pipe from the bank's head down into the turbine, and the
    // charge pipe from the compressor up toward the intake plenum.
    Vec3 headPt = bankRot(0.55f * b * side * 1.0f, d.deckTravel * 0.92f, 0.0f, 0.35f * b);
    headPt.x = side * std::fabs(headPt.x + side * 0.4f * b);
    lb.polyline({headPt, Vec3{c.x * 0.85f, d.deckTravel * 0.72f, turbC.z}, turbC + v * 0.45f * b}, pal::WHITE);
    lb.polyline({compC - v * 0.46f * b, Vec3{c.x * 0.6f, d.deckTravel * 0.30f, compC.z - 0.4f * b},
                 Vec3{0.0f, d.deckTravel * 0.95f, compC.z - 0.9f * b}}, pal::WHITE);
}

} // namespace

Vec3 strokeColor(Stroke s) {
    switch (s) {
        case Stroke::Intake:      return pal::BLUE;    // cool charge in
        case Stroke::Compression: return pal::YELLOW;  // charge squeezed
        case Stroke::Power:       return pal::RED;     // combustion (hot)
        case Stroke::Exhaust:     return pal::ORANGE;  // hot gas out
    }
    return pal::WHITE;
}

float engineViewRadius(const EngineConfig& cfg) {
    EngineDims d = dims(cfg);
    float r = std::max(d.zHalf + 0.06f, d.deckTravel + 0.10f);
    if (cfg.hasTurbo) r += 0.06f;
    return r;
}

void buildEngineWireframe(LineBatch& lb, const EngineSim& sim, std::vector<CylinderLabel>& labels,
                          bool drawGround) {
    const EngineConfig& cfg = sim.config();
    const EngineDims d = dims(cfg);
    const float b = d.bore, r = d.crankR, l = d.rodL;
    const float pinHalf = 0.16f * d.spacing;

    labels.clear();

    // Ground grid for orientation.
    if (drawGround) {
        float gy = -1.7f * r - 0.02f;
        float ext = d.zHalf + 0.12f;
        for (int i = -3; i <= 3; ++i) {
            float t = (float)i / 3.0f * ext;
            lb.line({-ext, gy, t}, {ext, gy, t}, pal::DIM);
            lb.line({t, gy, -ext}, {t, gy, ext}, pal::DIM);
        }
    }

    // Crankcase outline and main crank shaft.
    lb.box({0, -0.1f * r, 0}, {1.15f * b, 1.55f * r, d.zHalf}, pal::WHITE);
    lb.line({0, 0, -d.zHalf - 0.05f}, {0, 0, d.zHalf + 0.05f}, pal::WHITE);

    // Flywheel (rear) and pulley (front) — spokes make crank rotation obvious.
    float crankWorldRad = degToRad((float)std::fmod(sim.crankAngleDeg(), 360.0));
    Vec3 fu{1, 0, 0}, fv{0, 1, 0};
    Vec3 flyC{0, 0, d.zHalf + 0.08f};
    lb.circle(flyC, fu, fv, 1.5f * r, 28, pal::WHITE);
    for (int k = 0; k < 4; ++k) {
        float a = crankWorldRad + (float)k * 0.5f * PI_F;
        lb.line(flyC, flyC + (fu * std::sin(a) + fv * std::cos(a)) * 1.5f * r, pal::WHITE);
    }
    Vec3 pulC{0, 0, -d.zHalf - 0.06f};
    lb.circle(pulC, fu, fv, 0.7f * r, 20, pal::WHITE);
    for (int k = 0; k < 2; ++k) {
        float a = crankWorldRad + (float)k * PI_F;
        lb.line(pulC, pulC + (fu * std::sin(a) + fv * std::cos(a)) * 0.7f * r, pal::WHITE);
    }

    // Head deck rectangles (one per bank).
    int nBanks = cfg.layout == EngineLayout::Vee ? 2 : 1;
    for (int bk = 0; bk < nBanks; ++bk) {
        float beta = cfg.layout == EngineLayout::Vee
                         ? degToRad(cfg.vAngleDeg * 0.5f) * (bk == 1 ? 1.0f : -1.0f)
                         : 0.0f;
        float w = 0.78f * b, zl = d.zHalf * 0.88f;
        float deck = d.deckTravel + 0.04f * b;
        Vec3 c0 = bankRot(-w, deck, beta, -zl), c1 = bankRot(w, deck, beta, -zl);
        Vec3 c2 = bankRot(w, deck, beta, zl), c3 = bankRot(-w, deck, beta, zl);
        lb.line(c0, c1, pal::WHITE); lb.line(c1, c2, pal::WHITE);
        lb.line(c2, c3, pal::WHITE); lb.line(c3, c0, pal::WHITE);
    }

    // Per-cylinder: liner, piston, rod, crank throw, valves, combustion flash.
    for (int i = 0; i < cfg.cylinders; ++i) {
        const CylinderState& st = sim.cylinders()[i];
        CylPlacement pl = placement(cfg, d, i);
        float beta = pl.bankRad, z = pl.z;
        Vec3 axis = {std::sin(beta), std::cos(beta), 0};

        // Cylinder liner (fixed structure).
        float linerBase = l - r - 0.20f * b;
        lb.tube(bankRot(0, linerBase, beta, z), axis, 0.50f * b,
                d.deckTravel - linerBase, 18, 4, pal::WHITE);

        // Piston, colored by current stroke — red on the power stroke, so the
        // firing order ripples across the pistons as a travelling red flash.
        Vec3 col = strokeColor(st.stroke);
        float dtr = st.pistonTravel;
        lb.tube(bankRot(0, dtr - 0.15f * b, beta, z), axis, 0.44f * b, 0.50f * b, 14, 4, col);

        // Wrist pin and connecting rod (two rails + end circles).
        Vec3 wrist = bankRot(0, dtr, beta, z);
        lb.line(wrist + Vec3{0, 0, -0.16f * b}, wrist + Vec3{0, 0, 0.16f * b}, pal::WHITE);
        Vec3 pin = bankRot(r * std::sin(st.crankPinRad), r * std::cos(st.crankPinRad), beta, z);
        for (float off : {-0.05f, 0.05f}) {
            Vec3 o{0, 0, off * b};
            lb.line(pin + o, wrist + o, pal::WHITE);
        }
        Vec3 cu{1, 0, 0}, cv{0, 1, 0};
        lb.circle(pin, cu, cv, 0.14f * b, 12, pal::WHITE);
        lb.circle(wrist, cu, cv, 0.08f * b, 10, pal::WHITE);

        // Crank throw: web - pin - web, plus a counterweight wedge opposite the pin.
        Vec3 shaftA{0, 0, z - pinHalf}, shaftB{0, 0, z + pinHalf};
        Vec3 pinA{pin.x, pin.y, z - pinHalf}, pinB{pin.x, pin.y, z + pinHalf};
        lb.line(shaftA, pinA, pal::WHITE);
        lb.line(pinA, pinB, pal::WHITE);
        lb.line(pinB, shaftB, pal::WHITE);
        Vec3 cw{-pin.x * 0.85f, -pin.y * 0.85f, 0};
        lb.line(shaftA, Vec3{cw.x, cw.y, z - pinHalf}, pal::WHITE);
        lb.line(shaftB, Vec3{cw.x, cw.y, z + pinHalf}, pal::WHITE);
        lb.line(Vec3{cw.x, cw.y, z - pinHalf}, Vec3{cw.x, cw.y, z + pinHalf}, pal::WHITE);

        // Valves: white when seated; the intake switches to blue while open
        // (cool charge in), the exhaust to orange (hot gas out). Disc slides
        // down its stem by the lift amount.
        Vec3 perp = bankRot(1, 0, beta, 0); // in-plane sideways direction
        Vec3 deckC = bankRot(0, d.deckTravel, beta, z);
        Vec3 vv = cross(axis, perp); // completes the disc plane basis
        struct VDef { float side; float lift; Vec3 openCol; };
        for (const VDef& vd : {VDef{-0.24f, st.intakeLift, pal::BLUE},
                               VDef{0.24f, st.exhaustLift, pal::ORANGE}}) {
            Vec3 head = deckC + perp * (vd.side * b) - axis * (vd.lift * 0.14f * b);
            Vec3 vcol = vd.lift > 0.06f ? vd.openCol : pal::WHITE;
            lb.circle(head, perp, vv, 0.15f * b, 10, vcol);
            lb.line(head, head + axis * (0.45f * b), vcol);
        }

        // Combustion flash just under the deck during the early power stroke.
        if (st.combustion > 0.02f) {
            Vec3 fc = bankRot(0, d.deckTravel - 0.14f * b, beta, z);
            float fr = (0.10f + 0.30f * st.combustion) * b;
            for (int k = 0; k < 8; ++k) {
                float a = (float)k / 8.0f * 2.0f * PI_F + st.combustion * 2.0f;
                lb.line(fc, fc + (perp * std::cos(a) + vv * std::sin(a)) * fr, pal::YELLOW);
            }
            lb.line(fc, fc - axis * fr * 0.8f, pal::YELLOW);
        }

        labels.push_back({deckC + axis * (0.55f * b), i + 1});
    }

    // Twin turbos, one per bank, outboard of each head.
    if (cfg.hasTurbo) {
        float boostFrac = sim.turboSpoolFrac();
        drawTurbo(lb, d, -1.0f, boostFrac, sim.turboAngleDeg());
        drawTurbo(lb, d, 1.0f, boostFrac, sim.turboAngleDeg() * 1.13f);
    }
}
