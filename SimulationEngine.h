// SimulationEngine.h
// Author: Mashhood Ali
// Owns the whole simulation: the galaxies, their halos, the optional
// intruder, the presets, the sliders, the camera, the clock and the
// red exception banner. main.cpp drives it (Update, then Render),
// and UserInterface reads its state to draw the panels and the HUD.
//
// Physics model (honest label): RESTRICTED N-BODY, softened
// dual-core gravity (Toomre & Toomre 1972). The heavy cores pull
// every star; the stars do NOT pull each other. The CPU moves only
// the cores (semi-implicit Euler, fixed dt 1/60, Plummer softening
// 15 px, 1 sim second = 50 Myr); the GPU compute shader moves the
// 200,000+ stars in parallel (GpuRenderer::StepPhysics). This is
// NOT Barnes-Hut: there is no tree, no approximation of star-star
// gravity, because the stars have no gravity at all in this model.
#ifndef SIMULATION_ENGINE_H
#define SIMULATION_ENGINE_H

#include "CelestialBody.h"
#include "SpiralGalaxy.h"
#include "DarkMatterHalo.h"
#include "IntruderGalaxy.h"
#include "ScenarioMapper.h"
#include "Physics.h"
#include <cstddef>
#include <glad/glad.h>

// Classic enum (not enum class) for the four presets.
enum PresetKind
{
    PRESET_HEAD_ON = 0, // Head-on Collision
    PRESET_SLOW_MERGE,  // Slow Merge
    PRESET_FLYBY,       // Flyby
    PRESET_CUSTOM       // Custom Run
};

class SimulationEngine
{
private:
    CelestialBody* bodies[MAX_BODIES]; // everything, for the loop
    int bodyCount;
    SpiralGalaxy* milkyWay;
    SpiralGalaxy* andromeda;
    DarkMatterHalo* haloMW;
    DarkMatterHalo* haloAND;
    IntruderGalaxy* intruder; // NULL until "+ Add Third Galaxy"
    ScenarioMapper mapper;
    GLuint texBlue;  // the Milky Way picture
    GLuint texGold;  // the Andromeda picture (and the intruder's)

    // Invisible dummy stars that reserve the intruder's range in the
    // GPU field before it exists (size 0, lum 0, never drawn). When
    // the intruder is added, its real stars overwrite this range.
    StarParticle dummyStars[MAX_INTRUDER_STARS];
    int intruderRangeStart;

    int preset;         // 0-3, see PresetKind
    float speed;        // simulation speed, 0.1x - 3.0x
    int starPercent;    // star count, 25% - 100%
    float gravity;      // gravity strength, 0.10 G - 2.00 G
    bool haloEnabled;   // Dark Matter Halo checkbox (default on)
    bool haloRings;     // draw the halo rings (off on the menu screen,
                        // where they would cross the title)
    bool running;       // Run / Pause
    bool bloom;         // bloom on / off (default on)
    float zoom;         // camera zoom, 0.5x - 3.0x
    Vec2 pan;           // camera pan, in world pixels
    float simTime;      // seconds of simulation time
    int frameCount;     // frames since the engine started
    float fps;          // measured frames per second
    float fpsTimer;     // seconds since the last FPS update
    int fpsFrames;      // frames counted for the current FPS update
    float stepAcc;      // leftover real time waiting for a fixed step
    int selected;       // selected body index in bodies[], -1 = none
    bool merged;        // the two cores have become one
    float mergeFrames;  // frames since the merger (for the scale ramp)
    float mergeScale;   // picture scale after merging, 1.0 -> 1.55
    float bridgeTimer;  // sim-seconds since the bridge was reseeded

    char bannerText[256]; // the red exception banner's message
    float bannerTime;     // seconds left to show the banner (0 = hidden)

    // Pairwise core gravity: every body pulls every other body
    // (halos included, at half a core mass when enabled). A halo
    // sits exactly on its galaxy's core, so its pull on its own
    // galaxy is zero (the direction is zero) and its pull on the
    // other galaxy adds half a core mass, which is exactly right.
    void ComputeCoreAccelerations();
    // Place both galaxies at a preset's start positions and speeds,
    // rebuild their spirals, and rebuild the GPU field.
    void PlaceGalaxies(float mwX, float mwY, float mwVx, float mwVy,
                       float andX, float andY, float andVx, float andVy);
    // (Re)build the whole GPU field from the current galaxies.
    void BuildField();
    // Apply a preset's start positions and speeds.
    void ApplyPreset(int p);
    // Check whether the two cores have merged (closer than 30 px).
    void UpdateMergedState();
    // The two core positions and masses the GPU needs this step.
    // When merged, core 0 is the midpoint with double mass and
    // core 1 is disabled (mass 0).
    void GetComputeCores(float& c0x, float& c0y, float& m0,
                         float& c1x, float& c1y, float& m1,
                         float& c2x, float& c2y, float& m2);

public:
    SimulationEngine();
    ~SimulationEngine();

    // Create the galaxies and halos, load the settings, build the
    // GPU field. Returns false if a picture failed to load.
    bool Init();
    void Shutdown();

    // One frame: advance the physics (fixed steps) when running,
    // reseed the bridge, update the FPS and the banner timer.
    void Update(float realDt);
    // Draw the whole simulation into the renderer's current
    // viewport: pictures, halo rings, then the GPU particles.
    void Render();

    // --- presets and controls ---
    void SetPreset(int p);
    int GetPreset() const { return preset; }
    void SetSpeed(float s);
    float GetSpeed() const { return speed; }
    void SetStarPercent(int p);
    int GetStarPercent() const { return starPercent; }
    void SetGravity(float g);
    float GetGravity() const { return gravity; }
    void SetHalo(bool on);
    bool GetHalo() const { return haloEnabled; }
    // Whether the halo rings are drawn (the menu hides them).
    void SetHaloRings(bool show) { haloRings = show; }
    void SetRunning(bool r) { running = r; }
    bool IsRunning() const { return running; }
    void ToggleRunning() { running = !running; }
    void ToggleBloom() { bloom = !bloom; }
    bool IsBloom() const { return bloom; }
    void Reset();
    // Add the intruder dwarf galaxy. Throws SimulationException if
    // one already exists (maximum 3 galaxies: the banner shows the
    // message, the app keeps running).
    void AddThirdGalaxy();
    bool HasIntruder() const { return intruder != NULL; }
    SpiralGalaxy* GetMilkyWay() const { return milkyWay; }
    SpiralGalaxy* GetAndromeda() const { return andromeda; }
    IntruderGalaxy* GetIntruder() const { return intruder; }

    // --- camera ---
    void SetZoom(float z);
    float GetZoom() const { return zoom; }
    void ZoomBy(float factor) { SetZoom(zoom * factor); }
    void PanBy(float dx, float dy); // dx, dy in world pixels
    Vec2 GetPan() const { return pan; }

    // --- state for the HUD and the panels ---
    float GetSimTime() const { return simTime; }
    int GetFrameCount() const { return frameCount; }
    float GetFps() const { return fps; }
    // Screenshot mode steps physics at a fixed 1/60 s, so the
    // engine's own FPS meter would always read 60 there. main.cpp
    // measures the real wall-clock rate instead and overrides the
    // display with it, so the HUD never shows a fake number.
    void SetMeasuredFps(float f) { fps = f; }
    int GetActiveParticles() const;
    bool IsMerged() const { return merged; }
    int GetBodyCount() const { return bodyCount; }
    CelestialBody* GetBody(int i) const;
    int GetSelected() const { return selected; }
    void SetSelected(int i) { selected = i; }
    // Describe the selected body in buf, using dynamic_cast to say
    // what kind of body it really is (SpiralGalaxy, IntruderGalaxy
    // or DarkMatterHalo). Returns buf.
    const char* InspectSelected(char* buf, int bufSize);
    // Total kinetic energy of all bodies, read through the friend
    // class AstrophysicsAuditor (the only class allowed to read a
    // body's private energy numbers).
    float GetTotalKineticEnergy() const;
    float GetTotalEnergy() const;

    // --- the red exception banner ---
    void ShowBanner(const char* msg);
    const char* GetBanner() const { return bannerText; }
    float GetBannerTime() const { return bannerTime; }

    // --- persistence (ScenarioMapper, plain text, <fstream> only) ---
    bool SaveScenario(const char* name);
    bool LoadScenario(const char* name);
    bool SaveSettings();
    // Load settings.txt. A missing file means "use the defaults".
    // A corrupt value throws SimulationException (Init catches it,
    // shows the banner, and keeps the defaults).
    void LoadSettings();

    // Screenshot helper: put the two cores close together (120 px
    // apart, closing fast) with the clock already at 2.4 Gyr, so a
    // merger screenshot needs only ~240 frames instead of ~1200.
    // The physics from that state is real; only the starting state
    // is chosen for the shot.
    void JumpToMerger();
    // Screenshot helper: put the two cores 320 px apart (the disks
    // just overlapping, the bridge forming) with the clock at
    // 1.0 Gyr, so an approach screenshot needs only ~120 frames.
    void JumpToApproach();
};

#endif
