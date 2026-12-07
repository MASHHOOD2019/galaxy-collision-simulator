// Physics.h
// The physics constants for the restricted N-body galaxy collision.
// Two heavy galaxy cores pull every star. The stars do NOT pull each
// other (restricted N-body, Toomre & Toomre 1972). Semi-implicit Euler:
// velocity is updated first, then position. Fixed timestep dt = 1/60.
// Plummer softening epsilon = 15 pixels stops a star from feeling an
// infinite pull when it passes very close to a core.
// The numbers are the ones tuned and verified in the Phase 1 render
// proof (proof_compute2.cpp): they make the galaxies look right on
// screen. They are in PIXEL units, in a fixed 1920x1080 world.
// Author: Mashhood Ali
#ifndef PHYSICS_H
#define PHYSICS_H

// The simulation world: 1920x1080 pixels, the same size as the
// proof. The centre viewport shows this world scaled to fit.
const int WORLD_WIDTH = 1920;
const int WORLD_HEIGHT = 1080;
const float WORLD_CX = 960.0f;
const float WORLD_CY = 540.0f;

// Gravitational constant in PIXEL units (tuned by hand so the galaxies
// look right on screen). NEVER use the real 6.674e-11: in pixel units
// that number is far too small and nothing would move.
const float GRAVITY = 200.0f;

// Fixed timestep: the simulation always advances by 1/60 of a second
// per step, so it runs the same on a fast or slow computer.
const float FIXED_DT = 1.0f / 60.0f;

// Mass of one galaxy core (a made-up number, in simulation units).
// The halo, when on, adds half a core mass of dark matter.
const float CORE_MASS = 4000.0f;

// Mass of the intruder dwarf galaxy's core (a quarter of a big core).
const float INTRUDER_MASS = 1000.0f;

// Softening length in pixels. A star at distance d from a core feels
// the pull as if the distance were sqrt(d*d + e*e), so the force can
// never blow up to infinity. 15 pixels keeps the cores stable.
const float SOFTENING = 15.0f;

// Fastest speed any star may reach, in pixels per second. Without a
// cap, a star flung past a core would shoot off the screen.
const float MAX_STAR_SPEED = 300.0f;

// Fixed star counts. Each big galaxy gets 100,000 stars in the GPU
// field (200,000 in total, the Phase 1 verified count). The Star
// Count slider (25-100%) uses a prefix of each galaxy's range, so
// the HUD number is always the real simulated count, never a fake
// "1.2M particles" figure.
const int STARS_PER_GALAXY = 100000;
const int MAX_STARS = 200000;
const int MAX_GALAXIES = 10;

// Maximum bodies the engine can hold (2 galaxies + 2 halos + intruder
// + room to spare). Fixed array, no vector.
const int MAX_BODIES = 10;

// Stars in the intruder dwarf galaxy (a small spiral, 25,000).
const int MAX_INTRUDER_STARS = 25000;

// Gas particles in the pink tidal bridge between the cores.
const int BRIDGE_COUNT = 8000;

// Faint static background stars across the whole sky.
const int BG_COUNT = 2500;

// The whole SSBO field: 2 galaxies + intruder + bridge + background.
const int SSBO_TOTAL = 235500;

// Gas cloud size multiplier. The full gas size is 24-58 px; at 0.25
// the clouds are 6-14 px (the Phase 1 verified value, tuned so the
// gas is a soft glow, not a fog). Raise it on a stronger GPU.
const float GAS_SCALE = 0.25f;

// Galaxy radius in pixels (the disk a galaxy's stars fill).
const float GALAXY_RADIUS = 420.0f;

// Radius of the intruder dwarf galaxy in pixels.
const float INTRUDER_RADIUS = 180.0f;

// How far apart the two cores start, in pixels. The world is 1920
// wide, so 900 puts the Milky Way core at x=510 and the Andromeda
// core at x=1410, with room for the disks on each side.
const float GALAXY_SEPARATION = 900.0f;

// The two cores' starting speeds for a head-on collision, in pixels
// per second. They drift toward each other (22 each, closing at
// 44 px/s) so the tidal force pulls the gas into a bridge.
const float CORE_APPROACH_SPEED = 22.0f;

// Drag on the core motion, applied every step. 0.999 is a tiny drag:
// it slowly drains the cores' sideways energy so their orbits decay
// and they spiral into each other instead of passing through forever.
// This is a fudge, labelled honestly: real mergers use dynamical
// friction, which is a research topic, not a 2nd-semester project.
const float CORE_FRICTION = 0.999f;

// Distances that change the phase of the collision, in pixels:
// closer than 350 the galaxies are interacting (a bridge forms),
// closer than 80 they are merging, closer than 30 they are merged.
const float BRIDGE_DISTANCE = 350.0f;
const float MERGER_DISTANCE = 80.0f;
const float MERGED_DISTANCE = 30.0f;

// One sim-second equals 50 million years. The Time Elapsed readout
// shows this as Myr, and switches to Gyr once it passes 1000 Myr.
const float MYR_PER_SECOND = 50.0f;

// Camera scale: 1 pixel of the world = 0.06 kilo-light-years, so the
// 1920 px wide world shows 115.2 kly across at zoom 1.0x.
// (The real Milky Way is about 100 kly across.)
const float KLY_PER_PIXEL = 0.06f;

#endif
