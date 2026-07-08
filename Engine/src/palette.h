// The shared color language for the whole app — 3D view AND terminal UI use
// these same hard, flat colors. No gradients: an element is one solid color
// that switches with state.
//
//   WHITE   the machine: chassis, engine metal, grid, default UI text
//   RED     heat / danger: power stroke, brakes applied, warnings, redline
//   ORANGE  exhaust gas, drag vector, caution
//   YELLOW  compression, combustion flash, near-limit
//   GREEN   airflow streamlines, "running / OK"
//   BLUE    intake charge
//   CYAN    downforce, boost, "cool / info"
#pragma once
#include "mathlib.h"

namespace pal {

inline const Vec3 BLACK {0.0f, 0.0f, 0.0f};
inline const Vec3 WHITE {0.92f, 0.94f, 0.96f};
inline const Vec3 DIM   {0.34f, 0.37f, 0.41f};   // faint structure / minor grid
inline const Vec3 RED   {1.00f, 0.16f, 0.12f};
inline const Vec3 ORANGE{1.00f, 0.55f, 0.10f};
inline const Vec3 YELLOW{1.00f, 0.86f, 0.12f};
inline const Vec3 GREEN {0.20f, 0.92f, 0.32f};
inline const Vec3 BLUE  {0.22f, 0.45f, 1.00f};
inline const Vec3 CYAN  {0.30f, 0.80f, 1.00f};   // "light blue"

} // namespace pal
