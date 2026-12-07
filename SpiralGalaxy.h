// SpiralGalaxy.h
// Author: Mashhood Ali
// One whole spiral galaxy: a heavy core (this body itself) plus a
// fixed array of star particles in four spiral arms and a bulge.
// Milky Way has blue arms, Andromeda has gold/pink arms.
//
// The stars are built once by InitSpiralArms (the initial
// conditions, from the Phase 1 verified recipe) and uploaded to the
// GPU once by the renderer. After that the COMPUTE SHADER moves
// them (see GpuRenderer::StepPhysics): the CPU never touches a star
// again. That is why updatePhysics moves only the CORE here, and
// render() only draws this galaxy's range of the GPU field.
// The galaxy builds its own spiral shape, and the other core's pull
// is what stretches the disk into tidal tails and the bridge during
// a close pass.
//
// Colour mixes (linear HDR, from the design document):
//   Milky Way (BLUE_SCHEME): electric cyan / deep sapphire / ice-blue
//   Andromeda (GOLD_SCHEME): amber-gold / champagne-gold / magenta-pink
#ifndef SPIRAL_GALAXY_H
#define SPIRAL_GALAXY_H

#include "CelestialBody.h"
#include "StarParticle.h"
#include "Physics.h"
#include <glad/glad.h>

// Classic enum (not enum class) for the galaxy's colour scheme.
enum GalaxyColor
{
    BLUE_SCHEME, // Milky Way: blue arms, gold core
    GOLD_SCHEME  // Andromeda: gold arms, pink gas
};

class SpiralGalaxy : public CelestialBody
{
private:
    StarParticle particles[STARS_PER_GALAXY]; // fixed array of stars:
        // the initial conditions for the GPU field. The renderer
        // uploads them once; the compute shader moves them after.
    int particleCount;         // how many of the array slots are real stars
    int armCount;              // spiral arms, 4 for both our galaxies
    float spinDirection;       // +1 = counter-clockwise, -1 = clockwise
    float rotation;            // slow spin of the galaxy picture, in degrees
    GalaxyColor scheme;        // BLUE_SCHEME or GOLD_SCHEME
    GLuint galaxyTexture;      // photorealistic picture (OpenGL texture)
    float spriteScale;         // picture size = radius * spriteScale
    float spriteAlpha;         // 1 = full picture, 0 = faded away (merger)
    ColorF coreColor;          // colour of the core (blue or gold)
    int gpuStart;              // first particle of this galaxy in the SSBO

public:
    SpiralGalaxy();
    // name, colour scheme, starting position, and the picture texture.
    SpiralGalaxy(const char* name, GalaxyColor colorScheme,
                 float startX, float startY, GLuint texture);

    // Build the spiral's initial conditions: place the stars and give
    // every star its starting speed so the galaxy rotates instead of
    // falling into its own core. The colour mix comes from the scheme
    // (see above). The three layers (15% bulge, 65% arms, 20% gas)
    // are INTERLEAVED in the array, so any prefix of it (the Star
    // Count slider uses a prefix) keeps the same mix.
    void InitSpiralArms(float centreX, float centreY, float galaxyRadius,
                        int count, int arms, float spinDir);

    void SetGalaxyTexture(GLuint tex) { galaxyTexture = tex; }
    void SetSpriteScale(float s) { spriteScale = s; }
    void SetSpriteAlpha(float a) { spriteAlpha = a; }
    GLuint GetGalaxyTexture() const { return galaxyTexture; }
    float GetSpriteAlpha() const { return spriteAlpha; }
    GalaxyColor GetScheme() const { return scheme; }

    // Where this galaxy's stars start in the GPU field (set by the
    // engine after the renderer uploads them).
    void SetGpuStart(int s) { gpuStart = s; }
    int GetGpuStart() const { return gpuStart; }
    // The star array, for the renderer to upload once.
    const StarParticle* GetParticles() const { return particles; }

    // Move the core one physics step (semi-implicit Euler, using the
    // acceleration the engine set), and turn the picture a little.
    // The STARS are not moved here: the compute shader moves them
    // (GpuRenderer::StepPhysics). Moving 100,000 stars on the CPU
    // every step would be far too slow; the GPU does them all in
    // parallel.
    void updatePhysics(float dt, float gravityStrength);

    // Draw this galaxy's range of the GPU particle field, at the
    // camera zoom and pan (the renderer already holds the camera).
    void render(float zoom, Vec2 pan);

    // Draw the photorealistic picture into the current render target
    // (the scene framebuffer), centred on the core, turning slowly.
    void renderSprite(float zoom, Vec2 pan);

    // Draw the picture at an arbitrary centre, with a scale and
    // alpha multiplier. The engine uses this after the merger: the
    // two pictures are drawn either side of the merged core, scaled
    // up and (for Andromeda) faded, so no black voids are left where
    // the two discs were. WORLD coordinates; the renderer applies
    // the camera itself.
    void renderSpriteAt(float cx, float cy, float scaleMul, float alphaMul);

    const char* getBodyType() const { return "SpiralGalaxy"; }

    int GetParticleCount() const { return particleCount; }
    float GetRotation() const { return rotation; }

    // Move the whole galaxy sideways (used when the view gets wider).
    void ShiftX(float dx);
};

#endif
