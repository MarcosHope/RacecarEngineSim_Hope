// ImGui overlay: gauges, controls, per-cylinder table, warnings, 3D labels.
#pragma once
#include "car_sim.h"
#include "engine_sim.h"
#include "engine_visual.h"
#include "mathlib.h"
#include <vector>

struct UIActions {
    int switchMode = -1;     // >= 0: user picked that mode index
    bool resetCamera = false;
};

// Installs the green-phosphor terminal theme. Call once after ImGui init.
void applyTerminalStyle();

// Faint CRT scanlines over the whole viewport, drawn behind the panels.
void drawScanlines(float viewW, float viewH);

// Shared audio controls passed into both panels.
struct AudioUI {
    float* volume = nullptr;   // 0..1 master volume
    bool* muted = nullptr;
};

// Panel for the engine-only modes.
UIActions drawUI(EngineSim& sim, const std::vector<const char*>& modeNames, int currentMode,
                 AudioUI audio);

// Panel for the car modes.
UIActions drawCarUI(CarSim& car, const std::vector<const char*>& modeNames, int currentMode,
                    AudioUI audio);

// Draws cylinder numbers next to their bores, projected into the 3D view.
void drawCylinderLabels(const std::vector<CylinderLabel>& labels, const Mat4& viewProj,
                        float viewW, float viewH);
