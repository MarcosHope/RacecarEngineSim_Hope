// Builds the FE2 car wireframe: chassis, wings, suspension, wheels — with the
// live engine model embedded longitudinally behind the cockpit.
#pragma once
#include "car_sim.h"
#include "engine_visual.h"
#include "renderer.h"
#include <vector>

// Car frame: +x forward, +y up, +z to the car's left. Ground at y = 0.
void buildCarWireframe(LineBatch& lb, const CarSim& car, std::vector<CylinderLabel>& labels);

float carViewRadius(const CarConfig& cfg);
