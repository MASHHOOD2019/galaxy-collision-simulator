// IntruderGalaxy.h
// Author: Mashhood Ali
// The third galaxy: a small dwarf spiral that the user adds with the
// "+ Add Third Galaxy" button. THIS IS THE DIAMOND PROBLEM, solved:
// IntruderGalaxy inherits from GravitationalCore (the mass side) and
// from LuminousEmitter (the light side), and BOTH of those inherit
// VIRTUALLY from CelestialBody. So there is exactly ONE CelestialBody
// subobject inside an IntruderGalaxy: one position, one velocity,
// one mass, no ambiguity. The constructor initialises the virtual
// base (CelestialBody) directly, which is the rule for virtual
// inheritance: the most-derived class builds the virtual base.
// The intruder is a small spiral (25,000 stars, 2 arms, blue) with
// its own picture (the gold sprite, at a small scale).
// Like SpiralGalaxy, its stars are built once by InitSpiralArms and
// uploaded to the GPU once; the compute shader moves them after.
#ifndef INTRUDER_GALAXY_H
#define INTRUDER_GALAXY_H

#include "GravitationalCore.h"
#include "LuminousEmitter.h"
#include "StarParticle.h"
#include "Physics.h"
#include <glad/glad.h>

class IntruderGalaxy : public GravitationalCore, public LuminousEmitter
{
private:
    StarParticle particles[MAX_INTRUDER_STARS]; // fixed array of stars:
        // the initial conditions for the GPU field
    int particleCount;
    float rotation;    // slow spin of the picture, in degrees
    float spriteAlpha; // 1 = full picture, 0 = faded away
    int gpuStart;      // first particle of this galaxy in the SSBO

public:
    IntruderGalaxy();
    // The virtual base CelestialBody is initialised directly here
    // (position, mass, radius, name). The two parents are then built
    // on top of that single shared base.
    IntruderGalaxy(const char* name, float startX, float startY,
                   float startMass, float startRadius, GLuint texture);

    // Build the intruder's small spiral: the same recipe as a full
    // galaxy (15% bulge, 65% arms, 20% gas, interleaved so any
    // prefix keeps the mix), but with 2 arms and blue colours.
    void InitSpiralArms(float centreX, float centreY, float galaxyRadius,
                        int count);

    void SetSpriteAlpha(float a) { spriteAlpha = a; }
    float GetSpriteAlpha() const { return spriteAlpha; }

    // Where this galaxy's stars start in the GPU field (set by the
    // engine after the renderer uploads them).
    void SetGpuStart(int s) { gpuStart = s; }
    int GetGpuStart() const { return gpuStart; }
    // The star array, for the renderer to upload once.
    const StarParticle* GetParticles() const { return particles; }

    // Move the core one physics step (semi-implicit Euler, using the
    // acceleration the engine set). The STARS are not moved here:
    // the compute shader moves them (GpuRenderer::StepPhysics),
    // pulled by all three cores at once.
    void updatePhysics(float dt, float gravityStrength);

    // Draw this galaxy's range of the GPU particle field.
    void render(float zoom, Vec2 pan);

    // Draw the intruder's picture.
    void renderSprite(float zoom, Vec2 pan);

    // One name, no ambiguity: the diamond is resolved, so this single
    // override wins over both parents' getBodyType.
    const char* getBodyType() const { return "IntruderGalaxy"; }

    int GetParticleCount() const { return particleCount; }
};

#endif
