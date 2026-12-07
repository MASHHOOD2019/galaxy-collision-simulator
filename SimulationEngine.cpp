// SimulationEngine.cpp
// Author: Mashhood Ali
#include "SimulationEngine.h"
#include "GpuRenderer.h"
#include "AstrophysicsAuditor.h"
#include "SimulationException.h"
#include "Physics.h"
#include <math.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

SimulationEngine::SimulationEngine()
    : bodyCount(0), milkyWay(NULL), andromeda(NULL),
      haloMW(NULL), haloAND(NULL), intruder(NULL),
      texBlue(0), texGold(0), intruderRangeStart(0),
      preset(PRESET_HEAD_ON), speed(1.0f), starPercent(100),
      gravity(1.0f), haloEnabled(true), haloRings(true), running(true), bloom(true),
      zoom(1.0f), simTime(0.0f), frameCount(0), fps(0.0f),
      fpsTimer(0.0f), fpsFrames(0), stepAcc(0.0f), selected(-1),
      merged(false), mergeFrames(0.0f), mergeScale(1.0f),
      bridgeTimer(0.0f), bannerTime(0.0f)
{
    pan.x = 0.0f;
    pan.y = 0.0f;
    bannerText[0] = '\0';
    for (int i = 0; i < MAX_BODIES; i++)
    {
        bodies[i] = NULL;
    }
    // The dummy intruder stars are invisible: size 0, lum 0.
    // (They are never drawn, but if they ever were, they would
    // still be invisible.)
    for (int i = 0; i < MAX_INTRUDER_STARS; i++)
    {
        dummyStars[i].SetSize(0.0f);
        dummyStars[i].SetLum(0.0f);
    }
}

SimulationEngine::~SimulationEngine()
{
    Shutdown();
}

bool SimulationEngine::Init()
{
    // Deterministic star generation: the same spirals every run.
    srand(42);

    texBlue = g_renderer.GetBlueTexture();
    texGold = g_renderer.GetGoldTexture();
    if (texBlue == 0 || texGold == 0)
    {
        printf("SimulationEngine: a galaxy picture failed to load\n");
        return false;
    }

    // Settings first: the preset and the sliders come from
    // settings.txt when it exists. A corrupt value shows the red
    // banner and the defaults are kept (never a crash).
    try
    {
        LoadSettings();
    }
    catch (SimulationException& e)
    {
        ShowBanner(e.what());
    }

    milkyWay = new SpiralGalaxy("Milky Way", BLUE_SCHEME,
                                510.0f, 540.0f, texBlue);
    andromeda = new SpiralGalaxy("Andromeda", GOLD_SCHEME,
                                 1410.0f, 540.0f, texGold);
    haloMW = new DarkMatterHalo("Milky Way Halo", GALAXY_RADIUS);
    haloAND = new DarkMatterHalo("Andromeda Halo", GALAXY_RADIUS);
    haloMW->SetTarget(milkyWay);
    haloAND->SetTarget(andromeda);
    haloMW->SetEnabled(haloEnabled);
    haloAND->SetEnabled(haloEnabled);

    bodies[0] = milkyWay;
    bodies[1] = andromeda;
    bodies[2] = haloMW;
    bodies[3] = haloAND;
    bodyCount = 4;

    ApplyPreset(preset);
    g_renderer.SetStarPercent(starPercent);
    return true;
}

void SimulationEngine::Shutdown()
{
    // Delete in reverse order of creation. The intruder, when it
    // exists, is deleted too (it is in bodies[] as well).
    delete intruder;
    intruder = NULL;
    delete haloAND;
    haloAND = NULL;
    delete haloMW;
    haloMW = NULL;
    delete andromeda;
    andromeda = NULL;
    delete milkyWay;
    milkyWay = NULL;
    bodyCount = 0;
    for (int i = 0; i < MAX_BODIES; i++)
    {
        bodies[i] = NULL;
    }
}

void SimulationEngine::ApplyPreset(int p)
{
    if (p < 0) p = 0;
    if (p > 3) p = 3;
    preset = p;
    // The start positions are the preset. The spirals are rebuilt
    // around them, so the stars and the core always agree.
    switch (preset)
    {
    case PRESET_HEAD_ON:
        PlaceGalaxies(510.0f, 540.0f, 22.0f, 0.0f,
                      1410.0f, 540.0f, -22.0f, 0.0f);
        break;
    case PRESET_SLOW_MERGE:
        // A slow closing speed with a small sideways drift, so the
        // pair spirals into each other gracefully instead of
        // smashing straight through.
        PlaceGalaxies(510.0f, 540.0f, 8.0f, 3.0f,
                      1410.0f, 540.0f, -8.0f, -3.0f);
        break;
    case PRESET_FLYBY:
        // A 200 px vertical offset (the impact parameter): the pair
        // passes close, throws off long tidal tails, and flies on.
        // (With the 0.999/step drag they may still merge after a
        // few passes, which is what real galaxies do.)
        PlaceGalaxies(510.0f, 640.0f, 22.0f, 0.0f,
                      1410.0f, 440.0f, -22.0f, 0.0f);
        break;
    case PRESET_CUSTOM:
    default:
        PlaceGalaxies(510.0f, 540.0f, 22.0f, 0.0f,
                      1410.0f, 540.0f, -22.0f, 0.0f);
        break;
    }
}

void SimulationEngine::PlaceGalaxies(float mwX, float mwY, float mwVx, float mwVy,
                                     float andX, float andY, float andVx, float andVy)
{
    // Rebuild both spirals at the new centres. InitSpiralArms sets
    // the core position and the stars together, so they agree.
    milkyWay->InitSpiralArms(mwX, mwY, GALAXY_RADIUS,
                             STARS_PER_GALAXY, 4, 1.0f);
    milkyWay->SetVelocity(mwVx, mwVy);
    andromeda->InitSpiralArms(andX, andY, GALAXY_RADIUS,
                              STARS_PER_GALAXY, 4, 1.0f);
    andromeda->SetVelocity(andVx, andVy);
    // The halos sit on their galaxies' cores.
    haloMW->SetPosition(mwX, mwY);
    haloAND->SetPosition(andX, andY);
    // The intruder, if it was added, is rebuilt at its own start
    // (top centre, drifting down toward the pair).
    if (intruder != NULL)
    {
        intruder->InitSpiralArms(960.0f, 150.0f, INTRUDER_RADIUS,
                                 MAX_INTRUDER_STARS);
        intruder->SetVelocity(-10.0f, 25.0f);
    }
    // Fresh start: the clock, the merger and the bridge all reset.
    simTime = 0.0f;
    merged = false;
    mergeFrames = 0.0f;
    mergeScale = 1.0f;
    bridgeTimer = 0.0f;
    stepAcc = 0.0f;
    BuildField();
}

void SimulationEngine::BuildField()
{
    g_renderer.ResetField();
    int s0 = g_renderer.AddGalaxyField(milkyWay->GetParticles(),
                                       STARS_PER_GALAXY);
    milkyWay->SetGpuStart(s0);
    int s1 = g_renderer.AddGalaxyField(andromeda->GetParticles(),
                                       STARS_PER_GALAXY);
    andromeda->SetGpuStart(s1);
    if (intruder != NULL)
    {
        int s2 = g_renderer.AddGalaxyField(intruder->GetParticles(),
                                           MAX_INTRUDER_STARS);
        intruder->SetGpuStart(s2);
        intruderRangeStart = s2;
    }
    else
    {
        // Reserve the intruder's range with invisible dummy stars.
        // Its real stars overwrite this range when it is added.
        int s2 = g_renderer.AddGalaxyField(dummyStars, MAX_INTRUDER_STARS);
        intruderRangeStart = s2;
    }
    g_renderer.ReserveTailRanges();
    g_renderer.BuildBackgroundStars();
    // Seed the bridge at the starting core positions: without this
    // the bridge range is empty until the first reseed (2 sim-
    // seconds in, only once the cores are closer than 350 px), so
    // an approach shot taken early would show no bridge at all.
    g_renderer.ReseedBridge(milkyWay->GetX(), milkyWay->GetY(),
                            andromeda->GetX(), andromeda->GetY());
    g_renderer.UploadField();
    g_renderer.SetIntruderActive(intruder != NULL);
}

void SimulationEngine::ComputeCoreAccelerations()
{
    // Restricted N-body: every body pulls every other body with
    // softened gravity, a = G*M*r / (r^2 + eps^2)^1.5.
    float g = GRAVITY * gravity;
    for (int i = 0; i < bodyCount; i++)
    {
        CelestialBody* a = bodies[i];
        if (a == NULL) continue;
        float ax = 0.0f;
        float ay = 0.0f;
        for (int j = 0; j < bodyCount; j++)
        {
            if (i == j) continue;
            CelestialBody* b = bodies[j];
            if (b == NULL || b->GetMass() <= 0.0f) continue;
            float dx = b->GetX() - a->GetX();
            float dy = b->GetY() - a->GetY();
            float distSq = dx * dx + dy * dy + SOFTENING * SOFTENING;
            float dist = sqrtf(distSq);
            float f = g * b->GetMass() / (distSq * dist);
            ax += f * dx;
            ay += f * dy;
        }
        a->SetAcceleration(ax, ay);
    }
}

void SimulationEngine::GetComputeCores(float& c0x, float& c0y, float& m0,
                                       float& c1x, float& c1y, float& m1,
                                       float& c2x, float& c2y, float& m2)
{
    if (merged)
    {
        // One core now: the midpoint, with double the mass. The
        // second core is disabled (mass 0), so the stars feel a
        // single merged nucleus instead of two overlapping ones.
        c0x = (milkyWay->GetX() + andromeda->GetX()) * 0.5f;
        c0y = (milkyWay->GetY() + andromeda->GetY()) * 0.5f;
        m0 = CORE_MASS * 2.0f;
        c1x = andromeda->GetX();
        c1y = andromeda->GetY();
        m1 = 0.0f;
    }
    else
    {
        c0x = milkyWay->GetX();
        c0y = milkyWay->GetY();
        m0 = CORE_MASS;
        c1x = andromeda->GetX();
        c1y = andromeda->GetY();
        m1 = CORE_MASS;
    }
    if (intruder != NULL)
    {
        c2x = intruder->GetX();
        c2y = intruder->GetY();
        m2 = INTRUDER_MASS;
    }
    else
    {
        c2x = 0.0f;
        c2y = 0.0f;
        m2 = 0.0f;
    }
}

void SimulationEngine::UpdateMergedState()
{
    if (merged) return;
    float dx = andromeda->GetX() - milkyWay->GetX();
    float dy = andromeda->GetY() - milkyWay->GetY();
    float dist = sqrtf(dx * dx + dy * dy);
    if (dist < MERGED_DISTANCE)
    {
        merged = true;
        mergeFrames = 0.0f;
    }
}

void SimulationEngine::Update(float realDt)
{
    frameCount++;
    fpsTimer += realDt;
    fpsFrames++;
    if (fpsTimer >= 0.5f)
    {
        fps = (float)fpsFrames / fpsTimer;
        fpsTimer = 0.0f;
        fpsFrames = 0;
    }
    if (bannerTime > 0.0f)
    {
        bannerTime -= realDt;
        if (bannerTime < 0.0f) bannerTime = 0.0f;
    }
    if (!running) return;

    // Fixed steps: the physics always advances by 1/60 s, so it
    // runs the same on a fast or slow computer. At most 5 steps a
    // frame: on a very slow machine the sim just runs slower than
    // real time instead of freezing in a catch-up spiral.
    stepAcc += realDt * speed;
    int steps = 0;
    while (stepAcc >= FIXED_DT && steps < 5)
    {
        stepAcc -= FIXED_DT;
        steps++;
        simTime += FIXED_DT;

        ComputeCoreAccelerations();
        // The cores lose 0.1% of their speed every step (a fudge,
        // labelled honestly in Physics.h): it slowly drains their
        // sideways energy so their orbits decay and they spiral
        // into each other instead of passing through forever.
        for (int i = 0; i < bodyCount; i++)
        {
            CelestialBody* b = bodies[i];
            if (b == NULL) continue;
            if (b == milkyWay || b == andromeda || b == intruder)
            {
                b->SetVelocity(b->GetVx() * CORE_FRICTION,
                               b->GetVy() * CORE_FRICTION);
            }
        }
        for (int i = 0; i < bodyCount; i++)
        {
            if (bodies[i] != NULL)
            {
                bodies[i]->updatePhysics(FIXED_DT, gravity);
            }
        }
        UpdateMergedState();
        if (merged)
        {
            // The pictures scale up 1.0 -> 1.55 over ~120 frames.
            mergeFrames += 1.0f;
            float t = mergeFrames / 120.0f;
            if (t > 1.0f) t = 1.0f;
            mergeScale = 1.0f + 0.55f * t;
        }

        // The GPU moves the stars, pulled by the (possibly merged)
        // cores. The dissipation drains a little orbital energy
        // while the cores are close, so the nuclei spiral in.
        float c0x, c0y, m0, c1x, c1y, m1, c2x, c2y, m2;
        GetComputeCores(c0x, c0y, m0, c1x, c1y, m1, c2x, c2y, m2);
        float dx = andromeda->GetX() - milkyWay->GetX();
        float dy = andromeda->GetY() - milkyWay->GetY();
        float coreDist = sqrtf(dx * dx + dy * dy);
        float dissipation = (coreDist < BRIDGE_DISTANCE) ? 0.001f : 0.0f;
        float haloMass = haloEnabled ? CORE_MASS * 0.5f : 0.0f;
        g_renderer.StepPhysics(c0x, c0y, m0, c1x, c1y, m1,
                               c2x, c2y, m2, haloMass, gravity,
                               dissipation);

        // The bridge follows the cores: reseed it every 2 sim-seconds
        // while they are close enough to interact (but not after the
        // merger, when there is no gap left to bridge).
        if (!merged && coreDist < BRIDGE_DISTANCE)
        {
            bridgeTimer += FIXED_DT;
            if (bridgeTimer >= 2.0f)
            {
                bridgeTimer = 0.0f;
                g_renderer.ReseedBridge(milkyWay->GetX(), milkyWay->GetY(),
                                        andromeda->GetX(), andromeda->GetY());
            }
        }
    }
}

void SimulationEngine::Render()
{
    g_renderer.SetCamera(zoom, pan);
    g_renderer.BeginScene();
    // The pictures first (dimmed to 0.55 inside the picture shader,
    // so the GPU particles stay the brightest thing on screen).
    if (merged)
    {
        // One radiant remnant: the two pictures are drawn either
        // side of the merged core, scaled up, the gold one faded
        // to 0.55, so no black voids are left where the two discs
        // were (the Phase 1 merger defect).
        float midX = (milkyWay->GetX() + andromeda->GetX()) * 0.5f;
        float midY = (milkyWay->GetY() + andromeda->GetY()) * 0.5f;
        milkyWay->renderSpriteAt(midX - 180.0f, midY, mergeScale, 1.0f);
        andromeda->renderSpriteAt(midX + 180.0f, midY, mergeScale, 0.55f);
    }
    else
    {
        milkyWay->renderSprite(zoom, pan);
        andromeda->renderSprite(zoom, pan);
    }
    if (intruder != NULL)
    {
        intruder->renderSprite(zoom, pan);
    }
    // The halo rings, when the checkbox is on (and not on the menu,
    // where they would cross the title).
    if (haloEnabled && haloRings)
    {
        haloMW->renderSprite(zoom, pan);
        haloAND->renderSprite(zoom, pan);
    }
    // The GPU particles, additive, on top of the pictures.
    g_renderer.BeginParticlePass();
    milkyWay->render(zoom, pan);
    andromeda->render(zoom, pan);
    if (intruder != NULL)
    {
        intruder->render(zoom, pan);
    }
    // The bridge gas and the background stars are always drawn in
    // full (the Star Count slider never scales them down).
    g_renderer.DrawParticleRange(g_renderer.GetBridgeStart(), BRIDGE_COUNT);
    g_renderer.DrawParticleRange(g_renderer.GetBackgroundStart(), BG_COUNT);
    g_renderer.Composite(bloom);
}

void SimulationEngine::SetPreset(int p)
{
    if (p < 0) p = 0;
    if (p > 3) p = 3;
    if (p == preset && frameCount > 0)
    {
        // Same preset again: just reset to its start.
        Reset();
        return;
    }
    ApplyPreset(p);
}

void SimulationEngine::SetSpeed(float s)
{
    if (s < 0.1f) s = 0.1f;
    if (s > 3.0f) s = 3.0f;
    speed = s;
}

void SimulationEngine::SetStarPercent(int p)
{
    if (p < 25) p = 25;
    if (p > 100) p = 100;
    starPercent = p;
    g_renderer.SetStarPercent(starPercent);
}

void SimulationEngine::SetGravity(float g)
{
    if (g < 0.10f) g = 0.10f;
    if (g > 2.00f) g = 2.00f;
    gravity = g;
}

void SimulationEngine::SetHalo(bool on)
{
    haloEnabled = on;
    if (haloMW != NULL) haloMW->SetEnabled(on);
    if (haloAND != NULL) haloAND->SetEnabled(on);
}

void SimulationEngine::Reset()
{
    ApplyPreset(preset);
}

void SimulationEngine::AddThirdGalaxy()
{
    // Maximum 3 galaxies. A 4th attempt throws: main catches it and
    // shows the red banner, and the app keeps running (never a crash).
    if (intruder != NULL)
    {
        throw SimulationException(
            "Only 3 galaxies are allowed. Remove the intruder first.");
    }
    intruder = new IntruderGalaxy("Intruder", 960.0f, 150.0f,
                                  INTRUDER_MASS, INTRUDER_RADIUS, texGold);
    intruder->InitSpiralArms(960.0f, 150.0f, INTRUDER_RADIUS,
                             MAX_INTRUDER_STARS);
    intruder->SetVelocity(-10.0f, 25.0f);
    // Its real stars overwrite the reserved dummy range, in place:
    // the two big galaxies are untouched, nothing snaps back.
    intruder->SetGpuStart(intruderRangeStart);
    g_renderer.UploadRange(intruderRangeStart,
                           intruder->GetParticles(), MAX_INTRUDER_STARS);
    g_renderer.SetIntruderActive(true);
    bodies[bodyCount] = intruder;
    bodyCount++;
    ShowBanner("Third galaxy added: Intruder (dwarf spiral)");
}

void SimulationEngine::SetZoom(float z)
{
    if (z < 0.5f) z = 0.5f;
    if (z > 3.0f) z = 3.0f;
    zoom = z;
}

void SimulationEngine::PanBy(float dx, float dy)
{
    pan.x += dx;
    pan.y += dy;
    // The pan is clamped so the view cannot wander off into empty
    // space far outside the 1920x1080 world.
    if (pan.x > 500.0f) pan.x = 500.0f;
    if (pan.x < -500.0f) pan.x = -500.0f;
    if (pan.y > 500.0f) pan.y = 500.0f;
    if (pan.y < -500.0f) pan.y = -500.0f;
}

int SimulationEngine::GetActiveParticles() const
{
    return g_renderer.GetActiveParticles();
}

CelestialBody* SimulationEngine::GetBody(int i) const
{
    if (i < 0 || i >= bodyCount) return NULL;
    return bodies[i];
}

const char* SimulationEngine::InspectSelected(char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0) return "";
    if (selected < 0 || selected >= bodyCount || bodies[selected] == NULL)
    {
        snprintf(buf, (size_t)bufSize, "No galaxy selected");
        return buf;
    }
    CelestialBody* b = bodies[selected];
    // dynamic_cast: ask the object what it really is. This is the
    // selector inspection the spec requires, and it only works
    // because the classes use virtual functions (RTTI).
    SpiralGalaxy* g = dynamic_cast<SpiralGalaxy*>(b);
    if (g != NULL)
    {
        snprintf(buf, (size_t)bufSize,
                 "%s - Spiral galaxy, %d stars, core mass %.0f, %s arms",
                 b->GetName(), g->GetParticleCount(), b->GetMass(),
                 g->GetScheme() == BLUE_SCHEME ? "blue" : "gold");
        return buf;
    }
    IntruderGalaxy* in = dynamic_cast<IntruderGalaxy*>(b);
    if (in != NULL)
    {
        snprintf(buf, (size_t)bufSize,
                 "%s - Dwarf spiral (diamond inheritance), %d stars, "
                 "core mass %.0f",
                 b->GetName(), in->GetParticleCount(), b->GetMass());
        return buf;
    }
    DarkMatterHalo* h = dynamic_cast<DarkMatterHalo*>(b);
    if (h != NULL)
    {
        snprintf(buf, (size_t)bufSize,
                 "%s - Dark matter halo, %s, mass %.0f",
                 b->GetName(), h->IsEnabled() ? "on" : "off",
                 b->GetMass());
        return buf;
    }
    snprintf(buf, (size_t)bufSize, "%s - %s",
             b->GetName(), b->getBodyType());
    return buf;
}

float SimulationEngine::GetTotalKineticEnergy() const
{
    float total = 0.0f;
    for (int i = 0; i < bodyCount; i++)
    {
        if (bodies[i] != NULL)
        {
            total += AstrophysicsAuditor::GetKineticEnergy(bodies[i]);
        }
    }
    return total;
}

float SimulationEngine::GetTotalEnergy() const
{
    float total = 0.0f;
    for (int i = 0; i < bodyCount; i++)
    {
        if (bodies[i] != NULL)
        {
            total += AstrophysicsAuditor::GetTotalEnergy(bodies[i]);
        }
    }
    return total;
}

void SimulationEngine::ShowBanner(const char* msg)
{
    if (msg == NULL) return;
    int i = 0;
    while (msg[i] != '\0' && i < 255)
    {
        bannerText[i] = msg[i];
        i++;
    }
    bannerText[i] = '\0';
    bannerTime = 4.0f;
}

bool SimulationEngine::SaveScenario(const char* name)
{
    return mapper.Save(name, speed, starPercent, gravity,
                       haloEnabled, preset);
}

bool SimulationEngine::LoadScenario(const char* name)
{
    float s = 1.0f;
    int sp = 100;
    float g = 1.0f;
    bool h = true;
    int p = 0;
    if (!mapper.Load(name, s, sp, g, h, p))
    {
        return false;
    }
    // Validate the loaded values: a corrupt scenarios.txt throws
    // instead of silently applying nonsense.
    if (s < 0.1f || s > 3.0f || sp < 25 || sp > 100 ||
        g < 0.10f || g > 2.00f || p < 0 || p > 3)
    {
        throw SimulationException(
            "scenarios.txt has a bad value. Check the file.");
    }
    speed = s;
    SetStarPercent(sp);
    gravity = g;
    SetHalo(h);
    ApplyPreset(p);
    return true;
}

bool SimulationEngine::SaveSettings()
{
    // Plain key=value, one setting per line.
    FILE* f = fopen("settings.txt", "w");
    if (f == NULL) return false;
    fprintf(f, "speed=%.2f\n", speed);
    fprintf(f, "starPercent=%d\n", starPercent);
    fprintf(f, "gravity=%.2f\n", gravity);
    fprintf(f, "halo=%d\n", haloEnabled ? 1 : 0);
    fprintf(f, "bloom=%d\n", bloom ? 1 : 0);
    fprintf(f, "preset=%d\n", preset);
    fprintf(f, "zoom=%.2f\n", zoom);
    fclose(f);
    return true;
}

void SimulationEngine::LoadSettings()
{
    FILE* f = fopen("settings.txt", "r");
    if (f == NULL)
    {
        // No settings file yet: the defaults stand. (The defaults
        // are written out the first time the user saves.)
        return;
    }
    char line[256];
    while (fgets(line, 256, f) != NULL)
    {
        // key=value
        char* eq = strchr(line, '=');
        if (eq == NULL) continue;
        *eq = '\0';
        const char* key = line;
        const char* value = eq + 1;
        if (strcmp(key, "speed") == 0)
        {
            speed = (float)atof(value);
            if (speed < 0.1f || speed > 3.0f)
            {
                fclose(f);
                throw SimulationException(
                    "settings.txt: speed must be 0.1 - 3.0");
            }
        }
        else if (strcmp(key, "starPercent") == 0)
        {
            starPercent = atoi(value);
            if (starPercent < 25 || starPercent > 100)
            {
                fclose(f);
                throw SimulationException(
                    "settings.txt: starPercent must be 25 - 100");
            }
        }
        else if (strcmp(key, "gravity") == 0)
        {
            gravity = (float)atof(value);
            if (gravity < 0.10f || gravity > 2.00f)
            {
                fclose(f);
                throw SimulationException(
                    "settings.txt: gravity must be 0.10 - 2.00");
            }
        }
        else if (strcmp(key, "halo") == 0)
        {
            haloEnabled = (atoi(value) != 0);
        }
        else if (strcmp(key, "bloom") == 0)
        {
            bloom = (atoi(value) != 0);
        }
        else if (strcmp(key, "preset") == 0)
        {
            preset = atoi(value);
            if (preset < 0 || preset > 3)
            {
                fclose(f);
                throw SimulationException(
                    "settings.txt: preset must be 0 - 3");
            }
        }
        else if (strcmp(key, "zoom") == 0)
        {
            zoom = (float)atof(value);
            if (zoom < 0.5f || zoom > 3.0f)
            {
                fclose(f);
                throw SimulationException(
                    "settings.txt: zoom must be 0.5 - 3.0");
            }
        }
    }
    fclose(f);
}

void SimulationEngine::JumpToMerger()
{
    // Two cores 120 px apart, closing at 60 px/s: they merge in
    // about 2 sim-seconds (~120 frames), then the remnant has time
    // to settle. The clock is set to 2.4 Gyr, the age a real merger
    // remnant would show. The physics from this state is real;
    // only the starting state is chosen for the shot.
    PlaceGalaxies(900.0f, 540.0f, 30.0f, 0.0f,
                  1020.0f, 540.0f, -30.0f, 0.0f);
    simTime = 48.0f;
}

void SimulationEngine::JumpToApproach()
{
    // Two cores 420 px apart (the Phase 1 proof's approach state),
    // closing at 44 px/s: the disks are just overlapping and the
    // pink bridge is forming between them, like goal picture 4.
    // (320 px apart put the disks on top of each other: one blob,
    // no visible bridge.) The clock is set to 1.0 Gyr. The physics
    // from this state is real; only the starting state is chosen
    // for the shot. Take the shot at ~60 frames: 1 sim-second
    // later the cores are ~376 px apart, disks still distinct.
    PlaceGalaxies(750.0f, 540.0f, 22.0f, 0.0f,
                  1170.0f, 540.0f, -22.0f, 0.0f);
    simTime = 20.0f;
}
