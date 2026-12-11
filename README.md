# Galaxy Collision Simulator

Object-Oriented Programming semester project
Author: Mashhood Ali

Two spiral galaxies, Milky Way and Andromeda, collide under gravity.
The app shows the approach, the tidal bridge, the tidal tails, and
the merger, using a restricted N-body model (Toomre & Toomre 1972):
two heavy galaxy cores pull every star, and stars do not pull each
other.

## Screenshots

![Main menu](screenshots/menu.png)
![Approach phase](screenshots/approach.png)
![Merger phase](screenshots/merger.png)
![Approach phase with bloom off](screenshots/approach-no-bloom.png)

## What is real, and what is not

Real: the two cores pull the stars with Newton's law, with Plummer
softening so nothing divides by zero. The spiral arms, the tidal
bridge, the tidal tails and the merger shape are what a restricted
N-body model really does. The particle count on the HUD is the real
simulated count (200,000 stars + 8,000 bridge gas at 100%).

Not real: the picture is glowing 2D particles, not a telescope photo.
Stars in a real merger almost never hit each other. The "core
friction" that makes the two cores spiral together is a small
labelled fudge: real mergers use dynamical friction, which this
model does not simulate. The time scale (1 second = 50 million
years) is a display scale, not measured. The "200B stars" and
"300B stars" on the galaxy cards are the real astronomy labels for
how many stars each galaxy has; the app simulates 100,000 per
galaxy, which is the most this machine can do live.

## Controls

| Key / Button | What it does |
|---|---|
| Start / ENTER | Begin the simulation from the menu |
| SPACE | Pause / run |
| B | Bloom on / off |
| R | Reset to the starting positions |
| S | Save the scenario and settings |
| H | Hide / show the side panels |
| ESC | Back to the menu |
| Speed slider | 0.1x - 3.0x simulation speed |
| Star Count slider | 25% - 100% of the stars (live count shown) |
| Gravity slider | 0.10 G - 2.00 G gravity strength |
| Collision Mode | Head-on Collision / Slow Merge / Flyby / Custom Run |
| Dark Matter Halo | When on, each core is half a core mass heavier |
| + Add Third Galaxy | Adds a dwarf intruder galaxy (maximum 3 galaxies) |
| Mouse drag | Pan the view (inside the centre viewport only) |
| Mouse wheel | Zoom 0.5x - 3.0x (inside the viewport only) |

## Render layer (how the cinema look is made)

OpenGL 4.3 Core Profile, GLFW + GLAD, all OpenGL calls isolated in
`GpuRenderer` (no other class touches OpenGL). Two layers, both
drawn into an HDR (RGBA16F) scene framebuffer:

- Layer 1 (base, detail): two photographic galaxy pictures,
  `assets/galaxy_blue.png` (Milky Way) and `assets/galaxy_gold.png`
  (Andromeda), 1600x1600, dimmed to 0.55, centred on their cores,
  turning slowly. Their dark-blue backgrounds are thresholded to
  black so the sky stays pure #05070C, and they fade radially at
  the edges so no square edge shows. As the cores merge the two
  pictures scale up and sit either side of the merged core, so no
  black voids are left where the two discs were.
- Layer 2 (top, motion): the GPU particle field. Every star lives
  in an SSBO; a GLSL 4.30 compute shader (`shaders/galaxy_sim.comp`)
  pulls every star toward the galaxy cores in parallel, and a
  point-sprite shader draws them. The particles give the motion,
  the spiral arm streaming, the pink tidal bridge and the tails.
  Never flat circles: each point is a pinpoint core plus an
  exponential halo, gas is a soft wide falloff.

Then: bright pass (luminance > 1.2), two-pass separable Gaussian
blur, composite with exponential filmic tone mapping
(`1 - exp(-colour * 1.35)`). That is the bloom; B toggles it. The
UI is drawn after the composite, on the screen, never tone-mapped
and never bloomed.

Window is 1920x1080 (minimum 1280x720). The centre viewport shows
the 1920x1080 simulation world scaled to fit.

## Galaxy pictures (cinema layer)

Two photorealistic spiral pictures sit under the live star
particles. They are drawn with additive blending, centred on each
galaxy core, turning slowly with the galaxy. Black in the pictures
adds nothing under additive blending, so no square edges show. As
the cores merge, the gold picture fades to 0.55 (not 0), so the
remnant keeps gold detail blended with blue. The pictures are
decoration only: the physics and the tidal tails are the 200,000
live particles drawn on top. If the pictures are missing, the app
refuses to start (it needs them).

## Settings file

`settings.txt` sits next to the exe. Plain `key=value`, one per line:

    speed=1.00
    starPercent=100
    gravity=1.00
    halo=1
    bloom=1
    preset=0
    zoom=1.00

Preset: 0 = Head-on Collision, 1 = Slow Merge, 2 = Flyby,
3 = Custom Run. A value outside its range shows the red banner
and keeps the defaults instead of crashing. A missing settings.txt
is normal on the first run (the defaults stand).

Scenarios are saved the same way in `scenarios.txt`
(`ScenarioMapper`, plain text, `<fstream>` only).

## Classes (one class per .h/.cpp pair, classic header guards)

- `CelestialBody` - abstract base: position, velocity, mass,
  radius, pure virtual `updatePhysics` / `render` / `getBodyType`,
  `static int totalBodies`. Friend class `AstrophysicsAuditor`
  reads its private energy numbers for the HUD.
- `SpiralGalaxy : public CelestialBody` - Milky Way and Andromeda:
  spiral generation, orbital motion, tidal stretching.
- `DarkMatterHalo : public CelestialBody` - extra halo mass and a
  faint lensing ring when the checkbox is on.
- `GravitationalCore : virtual public CelestialBody` and
  `LuminousEmitter : virtual public CelestialBody` - the two sides
  of the diamond problem.
- `IntruderGalaxy : public GravitationalCore, public LuminousEmitter`
  - the third galaxy, built with virtual inheritance so there is
  exactly one shared `CelestialBody` inside it.
- `SimulationEngine` - owns `CelestialBody* bodies[10]`, the
  presets, sliders, camera, clock and red banner. Uses
  `dynamic_cast` to inspect the selected galaxy.
- `GpuRenderer` - the ONLY class that calls OpenGL: shaders, SSBO,
  framebuffers, bloom, font, screenshots.
- `UserInterface` - the menu, the header, both sidebars, the HUD
  pill, the red banner and the settings popup, all hand-drawn
  rectangles and text. No GUI library.
- `ScenarioMapper` - scenario and settings files, plain text.
- `SimulationException` - custom exception with a fixed char
  message. Caught in `main`; shows the red banner, never crashes.
- `StarParticle` - one star on the CPU side (converted into the
  SSBO field by the renderer).
- `main` - window, frame loop, screenshot mode.

Viva-safe rules the code follows: fixed arrays only, no
`std::vector` / `std::map` / `std::list` / `std::array`, no
templates, no lambdas, no smart pointers, no `enum class`
(classic `enum` only), `NULL`, member initializer lists, virtual
destructors, fixed char buffers for names.

## Physics constants (Physics.h)

- GRAVITY = 200 (tuned simulation units, NOT 6.674e-11)
- CORE_MASS = 4000, INTRUDER_MASS = 1000
- SOFTENING = 15 pixels (Plummer softening)
- FIXED_DT = 1/60 second, fixed step, semi-implicit Euler
- MYR_PER_SECOND = 50 (1 sim-second = 50 Myr)
- CORE_FRICTION = 0.999 (labelled fudge, see above)
- STARS_PER_GALAXY = 100,000 (200,000 total at 100%)
- BRIDGE_COUNT = 8,000 pink tidal bridge gas particles
- BG_COUNT = 2,500 background stars

## Performance (honest numbers)

The HUD shows the MEASURED frames per second, never a fixed
number. On this Linux machine (Mesa llvmpipe, software rendering,
no real GPU) it runs at about 2 FPS with 208,000 particles: the
simulation is correct, the graphics card is missing. On a real GPU
the same code targets 60 FPS. The 500,000 - 1,200,000 particle
target was not reached here: 200,000 is the verified count on
this machine, and the HUD shows that real number.

## Build - Visual Studio 2022 (Windows, the real build)

1. Open `GalaxyCollision.sln` in Visual Studio 2022 (Desktop
   development with C++ workload). No vcpkg, no downloads: GLFW
   3.4 source is vendored in `third_party/glfw`, GLAD is in
   `glad/`, and OpenGL comes from `opengl32.lib`.
2. Build > Build Solution (Release, x64).
3. Run `x64\Release\GalaxyCollision.exe`. A post-build step copies
   `assets`, `shaders`, `settings.txt` and `scenarios.txt` next
   to the exe, so it finds them automatically.

## Build - MinGW cross-compile (Linux, produces the Windows .exe)

    ./build-windows-mingw.sh

Produces `dist-windows/GalaxyCollision.exe` (PE32+ x86-64) with
`assets`, `shaders`, `settings.txt` and `scenarios.txt` next to
it. Run the exe from that folder on Windows.

## Build - Linux (verification build)

    make

Needs g++, GLFW 3 and OpenGL 4.3 (or Mesa llvmpipe for
screenshots): `sudo apt install libglfw3-dev libgl1-mesa-dev`.

## Screenshots (verification mode, no window shown)

    make shot-menu      # menu, 60 frames -> shot_menu.png
    make shot-approach  # workspace approach, 60 frames
    make shot-merger    # workspace merger, 240 frames
    make shot-nobloom   # approach with bloom off

Or directly:

    ./GalaxyCollision --shot menu|approach|merger [--frames N]
                      [--bloom on|off] [--out file.png]

## Requirements

- Windows 10/11 64-bit (for the .exe), or Linux with GLFW + Mesa
- Visual Studio 2022 with the Desktop development with C++
  workload (for the Windows build from source)
- OpenGL 4.3 or newer (the compute shader needs it)
