# Engine Sim | 4-Stroke Wireframe Learning Tool

A real-time 3D wireframe visualization of two four-stroke engines — plus two
complete race cars built around them — driven by physics you can poke at:
throttle, brake, gears, load, ignition, fuel. Watch pistons, rods, crank, and
valves move in sync with the thermodynamic cycle and see RPM, temperature,
fuel, boost, speed, grip, and downforce respond.

Four modes (keys `1`–`4` or the dropdown):

1. **3.5L twin-turbo V6** on an engine stand
2. **2.0L Mazda MZR inline-4** on an engine stand
3. **FE2 formula car** — an SCCA Formula Enterprises 2, the spec open-wheel
   car that races with exactly this Mazda MZR 2.0
4. **LMP3 prototype** — a Le-Mans-Prototype-3-style closed sports prototype
   around the twin-turbo V6. (The real class runs a spec Nissan V8, but the
   class numbers — ~1030 kg, ~440 hp, heavy downforce, ~170 mph — fit this V6
   almost exactly.)

In both cars the live engine model sits longitudinally behind the cockpit,
coupled through a clutch and a 6-speed sequential gearbox to the rear wheels —
you can watch the pistons fire while you drive.

### Look: black-and-white terminal

The whole app is one theme: a black-and-white monospace terminal with hard
color accents — no gradients. The panel has a seven-segment tachometer/speedo,
bracketed segmented gauge bars, uppercase section headers, and faint scanlines,
all white-on-black with color used only to flag state. The 3D view is a white
wireframe on black; every element is one solid palette color that *switches*
with state:

- **White** — the machine: chassis, grid, engine metal, wings, wheels, and all
  default UI text.
- **Red** — heat / danger: the piston on its power stroke (so the firing order
  ripples across the pistons as a red flash), **brake discs the moment the
  pedal is applied**, warnings, and the tach at the rev limit.
- **Blue** — the intake charge (intake valves, the piston on its intake
  stroke, the turbo compressor on boost).
- **Yellow** — compression stroke and the combustion flash.
- **Orange** — exhaust (valves, exhaust stroke) and the **drag** vector.
- **Green** — the **airflow streamlines** over and under the car, plus
  "running / OK" status.
- **Cyan (light blue)** — **downforce** vectors, boost, and coolant ("cool").

The same palette drives the UI accents (running = green, warnings = red/amber,
boost & downforce = cyan, drag = orange), so the panel and the 3D scene read as
one system. It lives in [src/palette.h](src/palette.h) — change a color once.

Everything engine-specific lives in a data config
([src/engine_config.h](src/engine_config.h)), everything car-specific in
[src/car_config.h](src/car_config.h):

| | 3.5L Twin-Turbo V6 | 2.0L Mazda MZR Inline-4 |
|---|---|---|
| Layout | 60° V, banks of 3 | single upright bank |
| Firing order | 1-4-2-5-3-6 (even fire, 120°) | 1-3-4-2 (180°) |
| Aspiration | twin turbos, up to 16 psi | naturally aspirated |
| Redline | 6500 rpm | 6700 rpm |

## Build

### The easy way (uses the portable toolchain already on this machine)

```powershell
.\build.ps1
.\build\engine_sim.exe
```

`build.ps1` uses CMake + Ninja + MinGW GCC from `C:\Users\hopem\devtools`
(a self-contained, no-admin-install toolchain set up alongside this project —
delete that folder to remove it). If `cmake` is already on your PATH (e.g. you
later install Visual Studio), the script uses that instead.

### The generic way (any machine with CMake + a C++17 compiler)

```
cmake -S . -B build
cmake --build build --config Release
```

Dependencies (GLFW 3.4, Dear ImGui 1.91.8) are downloaded automatically by
CMake FetchContent as source archives — no vcpkg, no git, no preinstalled libs
needed. First configure needs internet access; after that it's cached in `build/`.

One deliberate deviation from the usual stack: there is no glad/GLEW. Those
need a code generator (Python) or an extra dependency; instead
[src/gl_core.h](src/gl_core.h) declares the ~35 GL core functions this project
uses and loads them through `glfwGetProcAddress`. Same core-profile OpenGL,
one fewer moving part.

### Verify without a window

```
.\build\engine_sim.exe --selftest
```

Runs the simulation headless for both engines and both cars, and checks: idle
stability, observed firing order vs. config, rev-out under throttle, turbo lag
and boost build-up, overheating under sustained load, cool-down, stall and
restart — plus, for each car: neutral behavior, a full standing-start run
through the gears (0-60 time, top speed window, launch wheelspin), meaningful
downforce at speed, in-car boost for the LMP3, engine-braking coast-down,
>1 g braking to a stop, and over-rev downshift protection.

## Controls

Shared:

| Input | Action |
|---|---|
| `1` / `2` / `3` / `4` (or the dropdown) | V6 stand / MZR stand / FE2 / LMP3 |
| `I` | ignition on/off (watch it spin down, then the starter re-crank) |
| `R` | refuel |
| `X` | throttle to zero |
| `M` | mute / unmute audio |
| left-drag / scroll | orbit / zoom camera |
| `C` | reset camera |
| `Esc` | quit |

Engine-stand modes — the throttle is *sticky* (set it and it stays):

| Input | Action |
|---|---|
| `W` / `Up` (hold) | open throttle |
| `S` / `Down` (hold) | close throttle |
| `Space` | floor it |

The **load** slider is external resistance (think dyno brake or driving
uphill): more load pulls RPM down for a given throttle and builds heat faster.
The **fuel burn ×** slider accelerates consumption so you can watch the tank
drain (1× is roughly realistic, default 20×).

Car mode — pedals spring back when released:

| Input | Action |
|---|---|
| `W` / `Up` (hold) | throttle |
| `S` / `Down` (hold) | brake |
| `E` | shift up (from N into 1st) |
| `Q` | shift down (from 1st into N; refused if it would over-rev) |
| `Space` | instant full throttle |

## What you're looking at

- **Pistons** are colored by their current stroke — blue intake, yellow
  compression, orange power, gray exhaust — matching the legend and the
  per-cylinder table. At any instant the strokes are spread across cylinders
  exactly as the firing order dictates.
- **Valves**: cyan disc = intake, orange disc = exhaust; they slide open at the
  right crank angles, including a bit of overlap around exhaust TDC like a real
  cam.
- **Combustion flash**: the orange starburst under the head is the ignition
  event; the highlighted number in the "firing order" row is the cylinder that
  fired most recently.
- **Crank**: each throw is drawn at its true phase angle. On the V6 you can see
  the split-pin effect (paired throws 60° apart); on the I4 the classic
  flat-plane up-down-down-up crank. The flywheel spokes show crank rotation.
- **Turbos (V6)**: turbine + compressor wheels spin faster as boost builds and
  the housing glows orange with boost. Floor it at low RPM and watch boost lag
  behind — turbos need exhaust flow to spool.

## How the simulation works (short version)

All in [src/engine_sim.cpp](src/engine_sim.cpp), no rendering code:

- **RPM** isn't set directly. Each cylinder in its power stroke contributes a
  torque pulse (pressure decaying as the gas expands × the rod's lever arm on
  the crank); friction grows with RPM²; the load slider adds braking torque;
  net torque integrates through the crank's rotational inertia. That's why idle
  wobbles, why a 4-cylinder is lumpier than a 6, and why RPM overshoots into
  the rev limiter when unloaded.
- **Temperature** rises with produced power (plus extra with boost) and cools
  toward ambient at a rate that grows with the water pump / airflow (RPM).
  Past 115 °C torque derates; 120 °C+ is the overheat warning. Sustained
  full-throttle-under-load will get you there; idling recovers slowly.
- **Fuel** flow scales with displacement × RPM × throttle, and with boosted
  air on the V6. Below 12% you get a low-fuel warning; empty kills combustion.
- **Boost** chases a target set by RPM-dependent spool and throttle through a
  first-order lag (slow at low RPM, fast dump on lift-off) and multiplies
  combustion torque up to +75%.
- A **starter motor** cranks the engine whenever ignition is on and RPM falls
  below half idle, and an idle governor feeds in a little throttle to hold idle
  — so the engine starts, stalls, and restarts believably.

## How the cars work

All in [src/car_sim.cpp](src/car_sim.cpp) — one vehicle sim drives both the
FE2 and the LMP3 from their configs. The car owns the same `EngineSim` and
couples it to the wheels — nothing about the car's behavior is scripted:

- **Clutch**: transmits torque proportional to slip (viscous when nearly
  locked), capped at its friction capacity. An auto-clutch fades the capacity
  to zero below ~1100 rpm so you can't stall at a standstill — like a driver
  feathering the pedal. The clutch reaction torque is fed back into the
  engine's crank, so the engine bogs when the clutch bites, flares during
  wheelspin, and gets driven *by* the wheels on overrun (that's engine braking,
  for free).
- **Gearbox**: 6-speed sequential. Upshifts cut the ignition for ~120 ms (the
  dashboard shows SHIFT CUT); downshifts auto-blip the throttle to rev-match,
  and are refused if they'd send the engine past redline.
- **Tires**: drive force is capped at grip = μ × (weight on the rear axle +
  the rear share of downforce). Ask for more — say, dumping the clutch at high
  rpm in 1st — and you get WHEELSPIN: the rears visibly over-speed and the
  engine flares because the spinning tires can't react its torque.
- **Aero**: drag grows with v² and sets the top speed (~134 mph FE2, ~170 mph
  LMP3); downforce also grows with v², which is why the grip bar drops and
  braking g climbs the faster you go. The LMP3 makes roughly its own weight in
  downforce near top speed; the FE2 roughly half.
- **Timing**: every standing start arms a 0-60 mph timer; your last run stays
  on the dash. Try different launch techniques and see what actually helps.

### Seeing the aerodynamics

Once you're moving, the 3D view draws the aero forces directly:

- **Cyan (light blue) arrows** press down on the front and rear aero devices —
  their length scales with the downforce each end is producing right now. Watch
  them grow with the square of your speed.
- **Orange arrow** at the tail is drag, pulling the car backward. The dashboard
  shows what it costs in kW at your current speed — near top speed, almost all
  of the engine's power goes into pushing air.
- **Green streamlines** flow over the nose, canopy/cockpit, and wing, and
  *under the floor* — many of them across the width of the car so the flow is
  clearly visible, sliding backward with your speed. On the LMP3 you can watch
  the underbody streamlines kick up through the diffuser at the tail, which is
  where prototypes make cheap downforce.
- The dashboard's aero section breaks downforce into front/rear newtons, aero
  balance (% front), downforce as a % of car weight, and drag with its power
  cost.
- The brake discs turn **red the instant you touch the brake**, and the
  **BRAKES** section tracks disc temperature: braking dumps kinetic energy into
  the discs as heat (faster stops = more heat), which climbs toward brake fade
  if you lean on them — hold a long stop from high speed, or brake repeatedly,
  and watch the temperature build.

## Audio

The engine makes sound, synthesized live from the simulation — no sound files
and no audio library. On Windows it streams generated PCM through the built-in
`waveOut` API on a background thread ([src/audio.cpp](src/audio.cpp)); on other
platforms it compiles to a silent no-op.

The note is built from the **firing frequency** (rpm × cylinders ÷ 2 ÷ 60), so
the pitch tracks the sim exactly and the inline-4 and V6 sound different at the
same rpm. Throttle sets loudness, boost adds a rising turbo whistle, the rev
limiter chops the note into the bounce-off-redline "bap-bap", the starter
chugs before it catches, and the cars add wind rush with speed. Master volume
and a mute toggle (`M`) are in the panel's **AUDIO** section.

Things worth trying: hold the launch at ~4000 rpm vs. rolling away gently;
watch `rear grip used` hit 100% and the WHEELSPIN flash; lift off at speed and
watch the car slow on engine braking alone; try a downshift from 6th at high
rpm and see the over-rev protection refuse it; brake from top speed in the
LMP3 and watch braking g approach 2 g while the downforce arrows are long,
then fade as the car slows; do a long flat-out run and watch the coolant creep
up — the engine derates itself past 115 °C, and your top speed sags with it.

## Project layout

```
src/
  engine_config.h   engine definitions as data (the only place the two engines differ)
  engine_sim.h/cpp  engine physics: combustion, inertia, heat, fuel, boost — no rendering
  car_config.h      FE2 + LMP3 definitions as data (mass, gears, aero, tires, clutch, body style)
  car_sim.h/cpp     vehicle physics: clutch, gearbox, traction, aero, brakes — no rendering
  engine_visual.h/cpp  engine sim state -> wireframe line geometry
  car_visual.h/cpp  car wireframes (open-wheel + prototype bodies), aero arrows,
                    streamlines, live engine embedded via a LineBatch transform
  palette.h         the shared hard-color palette (3D view + UI accents)
  renderer.h/cpp    OpenGL 3.3 line-batch renderer + orbit camera
  gl_core.h/cpp     minimal GL function loader (replaces glad/GLEW)
  ui.h/cpp          Dear ImGui terminal panels: 7-seg readouts, segmented bars
  audio.h/cpp       waveOut engine-sound synthesis (Windows; no-op elsewhere)
  selftest.cpp      headless physics checks (--selftest)
  main.cpp          window, input, mode switching, audio, main loop
  mathlib.h         small vec3/mat4 library
```

Ideas to build on: knock at high boost + heat, per-cylinder misfire toggles to
*hear* the firing order, a lap-distance track with corners (lateral grip is
already half-modeled by the traction math), tire temperature/wear, a
torque/power curve plot recorded from your own pulls, ECU shift lights driven
from the real optimal shift points.
