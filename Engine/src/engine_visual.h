// Builds the engine wireframe from simulation state. Pure geometry generation —
// output is a LineBatch the renderer draws, plus world-space label anchors that
// the UI layer projects to screen for cylinder numbers.
#pragma once
#include "engine_sim.h"
#include "renderer.h"
#include <vector>

struct CylinderLabel {
    Vec3 worldPos;
    int number; // 1-based cylinder number
};

// drawGround adds a reference grid under the engine — turn it off when the
// engine is embedded in a larger scene (e.g. the FE2 car).
void buildEngineWireframe(LineBatch& lb, const EngineSim& sim, std::vector<CylinderLabel>& labels,
                          bool drawGround = true);

// Rough bounding radius of the engine, for camera framing.
float engineViewRadius(const EngineConfig& cfg);

// Color used for each stroke, shared with the UI legend.
Vec3 strokeColor(Stroke s);
