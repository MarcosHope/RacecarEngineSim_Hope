#include "ui.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

// ---- Black-and-white terminal with hard color accents (matches palette.h) ----
const ImVec4 C_TEXT  {0.88f, 0.90f, 0.93f, 1.0f};  // default text (white)
const ImVec4 C_DIM   {0.48f, 0.52f, 0.56f, 1.0f};  // dim / disabled (gray)
const ImVec4 C_HEAD  {1.00f, 1.00f, 1.00f, 1.0f};  // bright section headers
const ImVec4 C_WHITE {0.92f, 0.94f, 0.96f, 1.0f};
const ImVec4 C_RED   {1.00f, 0.28f, 0.22f, 1.0f};  // danger / heat / brake
const ImVec4 C_ORANGE{1.00f, 0.55f, 0.12f, 1.0f};  // drag / exhaust
const ImVec4 C_AMBER {1.00f, 0.80f, 0.18f, 1.0f};  // caution / near-limit
const ImVec4 C_GREEN {0.30f, 0.95f, 0.42f, 1.0f};  // running / OK / airflow
const ImVec4 C_CYAN  {0.35f, 0.80f, 1.00f, 1.0f};  // downforce / boost / cool

ImVec4 toIm(Vec3 c, float a = 1.0f) { return ImVec4(c.x, c.y, c.z, a); }
float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
bool flash() { return std::fmod(ImGui::GetTime(), 0.7) < 0.42; }

// Severity color for a 0..1 gauge: white -> amber -> red.
ImVec4 sevCol(float frac) {
    return frac < 0.70f ? C_TEXT : frac < 0.90f ? C_AMBER : C_RED;
}

// ---- Seven-segment display -------------------------------------------------
enum { SEG_A = 1, SEG_B = 2, SEG_C = 4, SEG_D = 8, SEG_E = 16, SEG_F = 32, SEG_G = 64 };

int segMask(char c) {
    switch (c) {
        case '0': return SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F;
        case '1': return SEG_B | SEG_C;
        case '2': return SEG_A | SEG_B | SEG_G | SEG_E | SEG_D;
        case '3': return SEG_A | SEG_B | SEG_G | SEG_C | SEG_D;
        case '4': return SEG_F | SEG_G | SEG_B | SEG_C;
        case '5': return SEG_A | SEG_F | SEG_G | SEG_C | SEG_D;
        case '6': return SEG_A | SEG_F | SEG_G | SEG_E | SEG_C | SEG_D;
        case '7': return SEG_A | SEG_B | SEG_C;
        case '8': return SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F | SEG_G;
        case '9': return SEG_A | SEG_B | SEG_C | SEG_D | SEG_F | SEG_G;
        case '-': return SEG_G;
        case 'N': return SEG_C | SEG_E | SEG_G;   // rendered as a lowercase 'n'
        default:  return 0;                        // space
    }
}

void drawDigit(ImDrawList* dl, ImVec2 o, float w, float h, float th, char c, ImU32 on, ImU32 off) {
    int m = segMask(c);
    float e = th * 0.55f;
    float L = o.x, R = o.x + w, T = o.y, B = o.y + h, M = o.y + h * 0.5f;
    float hx0 = L + e, hx1 = R - e, vy0 = T + e, vy1 = B - e;
    auto seg = [&](int bit, ImVec2 a, ImVec2 b) {
        dl->AddLine(a, b, (m & bit) ? on : off, th);
    };
    seg(SEG_A, {hx0, T}, {hx1, T});
    seg(SEG_B, {R, vy0}, {R, M});
    seg(SEG_C, {R, M}, {R, vy1});
    seg(SEG_D, {hx0, B}, {hx1, B});
    seg(SEG_E, {L, M}, {L, vy1});
    seg(SEG_F, {L, vy0}, {L, M});
    seg(SEG_G, {hx0, M}, {hx1, M});
}

// A big LED readout: dim label above, seven-seg digits, small caption below.
// Reserves its own layout box so callers can SameLine two of them.
void bigReadout(const char* digits, ImVec4 colv, const char* label, const char* sub) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    const float dw = 22, dh = 40, th = 4.5f, sp = th * 1.4f;
    ImU32 on = ImGui::GetColorU32(colv);
    ImU32 off = ImGui::GetColorU32(ImVec4(colv.x, colv.y, colv.z, 0.10f));
    float fs = ImGui::GetFontSize();

    dl->AddText(p, ImGui::GetColorU32(C_DIM), label);
    float digY = p.y + fs + 3;
    float x = p.x;
    int n = (int)std::strlen(digits);
    for (int i = 0; i < n; ++i) { drawDigit(dl, {x, digY}, dw, dh, th, digits[i], on, off); x += dw + sp; }
    float digW = n * dw + (n - 1) * sp;
    float subY = digY + dh + 3;
    if (sub && sub[0]) dl->AddText({p.x, subY}, ImGui::GetColorU32(C_DIM), sub);

    float labW = ImGui::CalcTextSize(label).x;
    float subW = sub ? ImGui::CalcTextSize(sub).x : 0;
    float totW = std::max(digW, std::max(labW, subW));
    float totH = (subY - p.y) + (sub && sub[0] ? fs : 0);
    ImGui::Dummy(ImVec2(totW, totH));
}

// Bracketed, segmented gauge bar with a centered value overlay. Full width.
void termBar(float frac, ImVec4 colv, const char* overlay) {
    frac = clamp01(frac);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    float h = ImGui::GetFontSize() + 9.0f;
    ImGui::Dummy(ImVec2(w, h));

    ImU32 on = ImGui::GetColorU32(colv);
    ImU32 dim = ImGui::GetColorU32(ImVec4(colv.x, colv.y, colv.z, 0.16f));
    ImU32 frame = ImGui::GetColorU32(C_DIM);
    float x0 = p.x, y0 = p.y, x1 = p.x + w, y1 = p.y + h, br = 6.0f;
    dl->AddLine({x0, y0}, {x0, y1}, frame); dl->AddLine({x0, y0}, {x0 + br, y0}, frame); dl->AddLine({x0, y1}, {x0 + br, y1}, frame);
    dl->AddLine({x1, y0}, {x1, y1}, frame); dl->AddLine({x1 - br, y0}, {x1, y0}, frame); dl->AddLine({x1 - br, y1}, {x1, y1}, frame);

    float ix0 = x0 + 5, ix1 = x1 - 5, iy0 = y0 + 4, iy1 = y1 - 4;
    int cells = std::max(1, (int)((ix1 - ix0) / 8.0f));
    float cellW = (ix1 - ix0) / cells;
    int lit = (int)(frac * cells + 0.5f);
    for (int i = 0; i < cells; ++i) {
        float cx0 = ix0 + i * cellW + 1, cx1 = ix0 + (i + 1) * cellW - 1;
        dl->AddRectFilled({cx0, iy0}, {cx1, iy1}, i < lit ? on : dim);
    }
    if (overlay && overlay[0]) {
        ImVec2 ts = ImGui::CalcTextSize(overlay);
        ImVec2 tp{(x0 + x1 - ts.x) * 0.5f, (y0 + y1 - ts.y) * 0.5f};
        // Dark backing plate so the readout stays legible over lit cells.
        dl->AddRectFilled({tp.x - 6, iy0}, {tp.x + ts.x + 6, iy1}, IM_COL32(0, 0, 0, 235));
        dl->AddText(tp, IM_COL32(240, 242, 245, 255), overlay);
    }
}

// Uppercase section header with an underline rule.
void termHeader(const char* s) {
    ImGui::Dummy(ImVec2(0, 3));
    ImGui::TextColored(C_HEAD, "%s", s);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    ImGui::GetWindowDrawList()->AddLine({p.x, p.y + 1}, {p.x + w, p.y + 1}, ImGui::GetColorU32(C_DIM));
    ImGui::Dummy(ImVec2(0, 5));
}

// Small `[ TEXT ]` status chip.
void chip(const char* text, ImVec4 col, bool sameLine = false) {
    if (sameLine) ImGui::SameLine();
    ImGui::TextColored(col, "[%s]", text);
}

int modeCombo(const std::vector<const char*>& modeNames, int currentMode) {
    int sel = currentMode;
    ImGui::SetNextItemWidth(-1);
    if (ImGui::Combo("##mode", &sel, modeNames.data(), (int)modeNames.size()) && sel != currentMode)
        return sel;
    return -1;
}

// Shared AUDIO section: mute toggle + master volume.
void audioSection(AudioUI audio) {
    if (!audio.volume || !audio.muted) return;
    termHeader("AUDIO");
    ImGui::Checkbox("MUTE [M]", audio.muted);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    float v = *audio.volume * 100.0f;
    if (ImGui::SliderFloat("##vol", &v, 0.0f, 100.0f, "VOL %.0f%%")) *audio.volume = v / 100.0f;
    ImGui::TextDisabled("engine note tracks rpm x cylinders; boost adds turbo whistle");
}

// RPM history ring buffer shared by both panels.
void rpmHistoryPlot(double rpm, float redline, float deltaTime) {
    static float hist[220] = {};
    static int pos = 0;
    static double timer = 0;
    timer += deltaTime;
    if (timer > 1.0 / 30.0) { timer = 0; hist[pos] = (float)rpm; pos = (pos + 1) % 220; }
    ImGui::PushStyleColor(ImGuiCol_PlotLines, C_TEXT);
    ImGui::PlotLines("##rpmhist", hist, 220, pos, "RPM", 0.0f, redline * 1.1f, ImVec2(-1, 44));
    ImGui::PopStyleColor();
}

} // namespace

void applyTerminalStyle() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 0; s.ChildRounding = 0; s.FrameRounding = 0; s.GrabRounding = 0;
    s.PopupRounding = 0; s.ScrollbarRounding = 0; s.TabRounding = 0;
    s.WindowBorderSize = 1; s.FrameBorderSize = 1; s.PopupBorderSize = 1;
    s.WindowPadding = ImVec2(11, 10);
    s.FramePadding = ImVec2(7, 4);
    s.ItemSpacing = ImVec2(7, 7);
    s.ScrollbarSize = 12;
    s.GrabMinSize = 10;

    ImVec4* c = s.Colors;
    ImVec4 bg{0.02f, 0.02f, 0.025f, 1.0f};       // near-black
    ImVec4 frame{0.10f, 0.11f, 0.12f, 1.0f};     // dark gray
    ImVec4 frameH{0.18f, 0.19f, 0.21f, 1.0f};
    c[ImGuiCol_Text] = C_TEXT;
    c[ImGuiCol_TextDisabled] = C_DIM;
    c[ImGuiCol_WindowBg] = bg;
    c[ImGuiCol_ChildBg] = bg;
    c[ImGuiCol_PopupBg] = ImVec4(0.04f, 0.04f, 0.05f, 0.98f);
    c[ImGuiCol_Border] = ImVec4(0.55f, 0.58f, 0.62f, 0.45f);
    c[ImGuiCol_FrameBg] = frame;
    c[ImGuiCol_FrameBgHovered] = frameH;
    c[ImGuiCol_FrameBgActive] = frameH;
    c[ImGuiCol_TitleBg] = ImVec4(0.07f, 0.07f, 0.08f, 1.0f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.14f, 0.15f, 0.17f, 1.0f);
    c[ImGuiCol_TitleBgCollapsed] = ImVec4(0.07f, 0.07f, 0.08f, 1.0f);
    c[ImGuiCol_Separator] = ImVec4(0.45f, 0.48f, 0.52f, 0.5f);
    c[ImGuiCol_Button] = frame;
    c[ImGuiCol_ButtonHovered] = frameH;
    c[ImGuiCol_ButtonActive] = ImVec4(0.26f, 0.27f, 0.30f, 1.0f);
    c[ImGuiCol_Header] = frame;
    c[ImGuiCol_HeaderHovered] = frameH;
    c[ImGuiCol_HeaderActive] = frameH;
    c[ImGuiCol_CheckMark] = C_WHITE;
    c[ImGuiCol_SliderGrab] = C_TEXT;
    c[ImGuiCol_SliderGrabActive] = C_WHITE;
    c[ImGuiCol_PlotLines] = C_TEXT;
    c[ImGuiCol_PlotHistogram] = C_TEXT;
    c[ImGuiCol_ScrollbarBg] = bg;
    c[ImGuiCol_ScrollbarGrab] = ImVec4(0.30f, 0.32f, 0.35f, 1.0f);
    c[ImGuiCol_ScrollbarGrabHovered] = C_DIM;
    c[ImGuiCol_TableBorderLight] = ImVec4(0.40f, 0.42f, 0.45f, 0.5f);
    c[ImGuiCol_TableBorderStrong] = ImVec4(0.55f, 0.58f, 0.62f, 0.6f);
    c[ImGuiCol_TableRowBgAlt] = ImVec4(0.10f, 0.10f, 0.12f, 0.5f);

    ImGui::GetIO().FontGlobalScale = 1.15f;
}

void drawScanlines(float viewW, float viewH) {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImU32 line = IM_COL32(190, 200, 210, 10);
    for (float y = 0; y < viewH; y += 3.0f) dl->AddLine(ImVec2(0, y), ImVec2(viewW, y), line);
}

UIActions drawUI(EngineSim& sim, const std::vector<const char*>& modeNames, int currentMode,
                 AudioUI audio) {
    UIActions actions;
    const EngineConfig& cfg = sim.config();
    ImGuiIO& io = ImGui::GetIO();
    char buf[80];

    ImGui::SetNextWindowPos(ImVec2(14, 14), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(438, io.DisplaySize.y - 28), ImGuiCond_FirstUseEver);
    ImGui::Begin("ENGINESIM // ENGINE BENCH", nullptr, ImGuiWindowFlags_NoCollapse);

    actions.switchMode = modeCombo(modeNames, currentMode);
    ImGui::TextDisabled("MODE SELECT [1-4]   CAM: drag + scroll   [C] reset view");

    // ---- Status line ----
    termHeader("STATUS");
    if (!sim.ignition) chip("IGNITION OFF", C_DIM);
    else if (sim.outOfFuel()) chip("OUT OF FUEL - [R] REFUEL", C_RED);
    else if (sim.starterActive()) chip("STARTER CRANKING", C_AMBER);
    else if (sim.running()) chip("RUNNING", C_GREEN);
    else chip("STOPPED", C_AMBER);
    if (sim.revLimiterActive()) chip("REV LIMIT", C_RED, true);
    if (sim.overheated() && flash()) chip("!! OVERHEAT - POWER CUT !!", C_RED, true);
    else if (sim.tempWarning() && !sim.overheated()) chip("TEMP HIGH", C_AMBER, true);
    if (sim.lowFuel() && !sim.outOfFuel() && flash()) chip("LOW FUEL", C_AMBER, true);

    // ---- Tach ----
    termHeader("TACHOMETER");
    float rpmFrac = (float)sim.rpm() / cfg.redlineRpm;
    std::snprintf(buf, sizeof(buf), "%5.0f", sim.rpm());
    char sub[48];
    std::snprintf(sub, sizeof(sub), "REDLINE %.0f", cfg.redlineRpm);
    bigReadout(buf, sevCol(rpmFrac), "ENGINE SPEED / RPM", sub);
    termBar(rpmFrac, sevCol(rpmFrac), nullptr);
    rpmHistoryPlot(sim.rpm(), cfg.redlineRpm, io.DeltaTime);
    ImGui::TextColored(C_TEXT, "TORQUE %5.0f Nm    POWER %6.1f kW",
                       sim.torqueNm(), sim.torqueNm() * sim.rpm() * 0.1047198 / 1000.0);

    // ---- Controls ----
    termHeader("CONTROLS");
    float pct = sim.throttle * 100.0f;
    if (ImGui::SliderFloat("THROTTLE", &pct, 0.0f, 100.0f, "%.0f%%")) sim.throttle = pct / 100.0f;
    ImGui::SetItemTooltip("hold W/Up to open, S/Down to close, X = cut, Space = floor it");
    float loadPct = sim.load * 100.0f;
    if (ImGui::SliderFloat("LOAD", &loadPct, 0.0f, 100.0f, "%.0f%%")) sim.load = loadPct / 100.0f;
    ImGui::SetItemTooltip("external load, like a dyno brake - more load pulls RPM down and builds heat");
    ImGui::Checkbox("IGNITION [I]", &sim.ignition);
    ImGui::SameLine();
    if (ImGui::Button("REFUEL [R]")) sim.refuel();

    // ---- Vitals ----
    termHeader("VITALS");
    float t = sim.coolantTempC();
    ImVec4 tCol = t < 95.0f ? C_CYAN : t < EngineSim::warnTempC ? C_AMBER : C_RED;
    std::snprintf(buf, sizeof(buf), "COOLANT  %.0f C", t);
    termBar((t - 20.0f) / 110.0f, tCol, buf);
    std::snprintf(buf, sizeof(buf), "FUEL  %.1f / %.0f L", sim.fuelLiters(), cfg.tankLiters);
    termBar(sim.fuelFraction(), sim.lowFuel() ? C_AMBER : C_TEXT, buf);
    if (cfg.hasTurbo) {
        std::snprintf(buf, sizeof(buf), "BOOST  %.1f psi", sim.boostPsi());
        termBar(sim.turboSpoolFrac(), C_CYAN, buf);
        if (sim.throttle > 0.4f && sim.turboSpoolFrac() < 0.5f && sim.rpm() < 3800.0)
            ImGui::TextDisabled("turbos spooling - they need exhaust flow (rpm) to build boost");
    }
    ImGui::SetNextItemWidth(150);
    ImGui::SliderFloat("FUEL BURN x", &sim.fuelBurnScale, 1.0f, 100.0f, "%.0fx");

    // ---- Cylinders ----
    termHeader("CYLINDERS");
    ImGui::TextColored(C_DIM, "FIRING ORDER");
    int active = sim.mostRecentlyFired();
    for (size_t k = 0; k < cfg.firingOrder.size(); ++k) {
        int cylNum = cfg.firingOrder[k];
        ImGui::SameLine();
        ImGui::TextColored((cylNum - 1) == active ? C_RED : C_DIM,
                           "%d%s", cylNum, k + 1 < cfg.firingOrder.size() ? " >" : "");
    }
    if (ImGui::BeginTable("cyls", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
        ImGui::TableSetupColumn("CYL", ImGuiTableColumnFlags_WidthFixed, 34.0f);
        ImGui::TableSetupColumn("STROKE", ImGuiTableColumnFlags_WidthFixed, 110.0f);
        ImGui::TableSetupColumn("INTAKE", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("EXHAUST", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();
        for (int i = 0; i < cfg.cylinders; ++i) {
            const CylinderState& c = sim.cylinders()[i];
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(C_TEXT, "%d", i + 1);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextColored(toIm(strokeColor(c.stroke)), "%s", strokeName(c.stroke));
            ImGui::TableSetColumnIndex(2);
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, C_CYAN);
            ImGui::PushID(i * 2);
            ImGui::ProgressBar(c.intakeLift, ImVec2(-1, 6), "");
            ImGui::PopID();
            ImGui::PopStyleColor();
            ImGui::TableSetColumnIndex(3);
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, C_RED);
            ImGui::PushID(i * 2 + 1);
            ImGui::ProgressBar(c.exhaustLift, ImVec2(-1, 6), "");
            ImGui::PopID();
            ImGui::PopStyleColor();
        }
        ImGui::EndTable();
    }
    ImGui::TextDisabled("piston = stroke: blue intake / yellow compression / red power / orange exhaust");

    audioSection(audio);

    if (ImGui::CollapsingHeader("KEYS")) {
        ImGui::BulletText("W/Up open throttle, S/Down close, Space floor, X cut");
        ImGui::BulletText("1-4 mode, I ignition, R refuel, M mute");
        ImGui::BulletText("drag orbit, scroll zoom, C reset, Esc quit");
    }

    ImGui::End();
    return actions;
}

UIActions drawCarUI(CarSim& car, const std::vector<const char*>& modeNames, int currentMode,
                    AudioUI audio) {
    UIActions actions;
    EngineSim& sim = car.engine();
    const CarConfig& cfg = car.config();
    const EngineConfig& eng = cfg.engine;
    ImGuiIO& io = ImGui::GetIO();
    char buf[96];

    ImGui::SetNextWindowPos(ImVec2(14, 14), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(452, io.DisplaySize.y - 28), ImGuiCond_FirstUseEver);
    ImGui::Begin("ENGINESIM // VEHICLE TELEMETRY", nullptr, ImGuiWindowFlags_NoCollapse);

    actions.switchMode = modeCombo(modeNames, currentMode);
    ImGui::TextDisabled("%s", cfg.blurb.c_str());

    // ---- Status ----
    termHeader("STATUS");
    if (!sim.ignition) chip("IGNITION OFF", C_DIM);
    else if (sim.outOfFuel()) chip("OUT OF FUEL - [R] REFUEL", C_RED);
    else if (sim.starterActive()) chip("STARTER CRANKING", C_AMBER);
    else if (sim.running()) chip("RUNNING", C_GREEN);
    else chip("STOPPED", C_AMBER);
    if (car.shiftCutActive()) chip("SHIFT CUT", C_AMBER, true);
    if (sim.revLimiterActive()) chip("REV LIMIT", C_RED, true);
    if (car.wheelSpin() && flash()) chip("WHEELSPIN", C_AMBER, true);
    if (sim.overheated() && flash()) chip("!! OVERHEAT !!", C_RED, true);
    else if (sim.tempWarning() && !sim.overheated()) chip("TEMP HIGH", C_AMBER, true);
    if (sim.lowFuel() && !sim.outOfFuel() && flash()) chip("LOW FUEL", C_AMBER, true);
    if (car.downshiftBlocked()) ImGui::TextColored(C_RED, "downshift blocked - would over-rev");

    // ---- Speed + gear ----
    ImGui::Dummy(ImVec2(0, 4));
    std::snprintf(buf, sizeof(buf), "%3.0f", car.speedMph());
    char kmh[32]; std::snprintf(kmh, sizeof(kmh), "%.0f km/h", car.speedKph());
    bigReadout(buf, C_WHITE, "SPEED / MPH", kmh);
    ImGui::SameLine(0, 26);
    char gearStr[4];
    if (car.gear() == 0) std::snprintf(gearStr, sizeof(gearStr), "N");
    else std::snprintf(gearStr, sizeof(gearStr), "%d", car.gear());
    bigReadout(gearStr, C_WHITE, "GEAR", "[E]/[Q]");

    // ---- Engine / tach ----
    termHeader("ENGINE");
    float rpmFrac = (float)sim.rpm() / eng.redlineRpm;
    bool canShift = car.gear() < (int)cfg.gearRatios.size();
    std::snprintf(buf, sizeof(buf), "%.0f rpm / %.0f", sim.rpm(), eng.redlineRpm);
    termBar(rpmFrac, sevCol(rpmFrac), buf);
    if (rpmFrac > 0.93f && canShift && flash())
        ImGui::TextColored(C_RED, ">>> SHIFT UP <<<");
    rpmHistoryPlot(sim.rpm(), eng.redlineRpm, io.DeltaTime);
    ImGui::TextColored(C_TEXT, "TORQUE %5.0f Nm   POWER %5.1f kW",
                       sim.torqueNm(), sim.torqueNm() * sim.rpm() * 0.1047198 / 1000.0);

    // ---- Pedals ----
    termHeader("PEDALS");
    std::snprintf(buf, sizeof(buf), "THROTTLE  %.0f%%", car.throttle * 100.0f);
    termBar(car.throttle, C_TEXT, buf);
    std::snprintf(buf, sizeof(buf), "BRAKE  %.0f%%", car.brake * 100.0f);
    termBar(car.brake, C_RED, buf);
    ImGui::TextDisabled("hold W/Up throttle, S/Down brake (springs back)");

    // ---- Driveline / grip ----
    termHeader("DRIVELINE");
    const char* clutchState = car.gear() == 0 ? "OPEN (N)"
                              : std::fabs(car.clutchSlipRpm()) > 80.0f ? "SLIPPING" : "LOCKED";
    ImGui::TextColored(C_TEXT, "CLUTCH %-9s SLIP %5.0f rpm", clutchState, car.clutchSlipRpm());
    float gripUsed = car.tractionLimitN() > 1.0f ? std::fabs(car.driveForceN()) / car.tractionLimitN() : 0.0f;
    std::snprintf(buf, sizeof(buf), "REAR GRIP USED  %.0f%%", gripUsed * 100.0f);
    termBar(gripUsed, gripUsed > 0.98f ? C_AMBER : C_TEXT, buf);
    ImGui::TextColored(C_TEXT, "DRIVE %6.0f N    ACCEL %+5.2f g", car.driveForceN(), car.longG());

    // ---- Aerodynamics ----
    termHeader("AERODYNAMICS");
    ImGui::TextDisabled("blue arrows = downforce, orange = drag, green = airflow");
    float df = car.downforceN();
    float aeroWeight = cfg.massKg > 1.0f ? df / (cfg.massKg * 9.81f) : 0.0f;
    std::snprintf(buf, sizeof(buf), "DOWNFORCE  %.0f N  (%.0f%% of weight)", df, aeroWeight * 100.0f);
    termBar(aeroWeight > 1.5f ? 1.0f : aeroWeight / 1.5f, C_CYAN, buf);
    ImGui::TextColored(C_TEXT, "  FRONT %5.0f N  REAR %5.0f N  BAL %.0f%% F",
                       car.downforceFrontN(), car.downforceRearN(),
                       df > 1.0f ? car.downforceFrontN() / df * 100.0f : 0.0f);
    std::snprintf(buf, sizeof(buf), "DRAG  %.0f N  =  %.1f kW lost", car.dragN(), car.dragPowerKW());
    termBar(std::fmin(car.dragPowerKW() / 200.0f, 1.0f), C_ORANGE, buf);
    ImGui::TextDisabled("both grow with speed squared - grip + braking improve with speed");

    // ---- Brakes ----
    termHeader("BRAKES");
    float bhf = car.brakeHeatFrac();
    ImVec4 bCol = bhf < 0.02f ? C_TEXT : sevCol(bhf * 0.9f + 0.1f);
    std::snprintf(buf, sizeof(buf), "DISC TEMP  %.0f C", car.brakeTempC());
    termBar(std::fmin(car.brakeTempC() / 650.0f, 1.0f), bCol, buf);
    if (bhf > 0.75f && flash()) ImGui::TextColored(C_RED, "discs glowing hot - fade risk");
    else ImGui::TextDisabled("braking energy heats the discs - they glow red in the 3D view");

    // ---- Timing ----
    termHeader("TIMING");
    if (car.lastZeroSixty() > 0.0f) ImGui::TextColored(C_GREEN, "LAST 0-60 mph : %.2f s", car.lastZeroSixty());
    else ImGui::TextDisabled("0-60 mph: launch from a standstill to set a time");
    ImGui::TextColored(C_TEXT, "ODOMETER  %.0f m", car.odometerM());

    // ---- Engine vitals ----
    termHeader("ENGINE VITALS");
    float t = sim.coolantTempC();
    ImVec4 tCol = t < 95.0f ? C_CYAN : t < EngineSim::warnTempC ? C_AMBER : C_RED;
    std::snprintf(buf, sizeof(buf), "COOLANT  %.0f C", t);
    termBar((t - 20.0f) / 110.0f, tCol, buf);
    std::snprintf(buf, sizeof(buf), "FUEL  %.1f / %.0f L", sim.fuelLiters(), eng.tankLiters);
    termBar(sim.fuelFraction(), sim.lowFuel() ? C_AMBER : C_TEXT, buf);
    if (eng.hasTurbo) {
        std::snprintf(buf, sizeof(buf), "BOOST  %.1f psi", sim.boostPsi());
        termBar(sim.turboSpoolFrac(), C_CYAN, buf);
    }
    ImGui::Checkbox("IGNITION [I]", &sim.ignition);
    ImGui::SameLine();
    if (ImGui::Button("REFUEL [R]")) car.refuel();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(96);
    ImGui::SliderFloat("BURN x", &sim.fuelBurnScale, 1.0f, 100.0f, "%.0fx");

    // ---- Cylinders ----
    ImGui::TextColored(C_DIM, "CYL");
    for (int i = 0; i < eng.cylinders; ++i) {
        const CylinderState& c = sim.cylinders()[i];
        ImGui::SameLine();
        ImGui::TextColored(toIm(strokeColor(c.stroke)), "%d:%c", i + 1, strokeName(c.stroke)[0]);
    }

    audioSection(audio);

    if (ImGui::CollapsingHeader("KEYS")) {
        ImGui::BulletText("W/Up throttle, S/Down brake, Space floor, X cut");
        ImGui::BulletText("E shift up, Q shift down (1st -> N)");
        ImGui::BulletText("1-4 mode, I ignition, R refuel, M mute");
        ImGui::BulletText("drag orbit, scroll zoom, C reset, Esc quit");
    }

    ImGui::End();
    return actions;
}

void drawCylinderLabels(const std::vector<CylinderLabel>& labels, const Mat4& viewProj,
                        float viewW, float viewH) {
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    for (const auto& lab : labels) {
        float sx, sy;
        if (!projectToScreen(viewProj, lab.worldPos, viewW, viewH, sx, sy)) continue;
        char buf[8];
        std::snprintf(buf, sizeof(buf), "%d", lab.number);
        dl->AddText(ImVec2(sx - 3, sy - 7), IM_COL32(235, 240, 245, 220), buf);
    }
}
