// IntruderGalaxy.cpp
// Author: Mashhood Ali
// The generation recipe is the same Phase 1 verified one as
// SpiralGalaxy (proof_compute2.cpp, GenerateGalaxy): the same three
// layers, the same speeds, the same palettes. Only the shape differs:
// 2 arms instead of 4, a smaller radius, and the orbital speed uses
// the intruder's own core mass (INTRUDER_MASS), because a dwarf's
// stars orbit a lighter core.
#include "IntruderGalaxy.h"
#include "GpuRenderer.h"
#include "Physics.h"
#include <math.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static float Random01()
{
    return (float)rand() / (float)RAND_MAX;
}

static float Gaussian()
{
    float u1 = Random01();
    float u2 = Random01();
    if (u1 < 1e-6f) u1 = 1e-6f;
    return sqrtf(-2.0f * logf(u1)) * cosf(2.0f * (float)M_PI * u2);
}

static float SrgbToLinear(float c)
{
    if (c <= 0.04045f) return c / 12.92f;
    return powf((c + 0.055f) / 1.055f, 2.4f);
}

static void HexColor(int hex, float& r, float& g, float& b)
{
    float sr = (float)((hex >> 16) & 0xFF) / 255.0f;
    float sg = (float)((hex >> 8) & 0xFF) / 255.0f;
    float sb = (float)(hex & 0xFF) / 255.0f;
    r = SrgbToLinear(sr);
    g = SrgbToLinear(sg);
    b = SrgbToLinear(sb);
}

// Circular orbit speed that matches the compute shader's softened
// gravity, for the intruder's own core mass (see SpiralGalaxy.cpp
// for why this formula, not sqrt(G*M/(r+eps))).
static float CircularSpeedIntruder(float r)
{
    float r2 = r * r + SOFTENING * SOFTENING;
    return sqrtf(GRAVITY * INTRUDER_MASS * r * r / (r2 * sqrtf(r2)));
}

IntruderGalaxy::IntruderGalaxy()
    : CelestialBody(), GravitationalCore(), LuminousEmitter(),
      particleCount(0), rotation(0.0f), spriteAlpha(1.0f), gpuStart(0)
{
}

IntruderGalaxy::IntruderGalaxy(const char* name, float startX, float startY,
                               float startMass, float startRadius, GLuint texture)
    // The virtual base is built DIRECTLY by the most-derived class.
    // This is the whole point of virtual inheritance: one shared base.
    : CelestialBody(startX, startY, 0.0f, 0.0f, startMass, startRadius, name),
      GravitationalCore(startMass),
      LuminousEmitter(texture, 1.0f),
      particleCount(0), rotation(0.0f), spriteAlpha(1.0f), gpuStart(0)
{
}

void IntruderGalaxy::InitSpiralArms(float centreX, float centreY,
                                    float galaxyRadius, int count)
{
    radius = galaxyRadius;
    if (count > MAX_INTRUDER_STARS)
    {
        count = MAX_INTRUDER_STARS;
    }
    if (count < 0)
    {
        count = 0;
    }
    particleCount = count;
    position.x = centreX;
    position.y = centreY;
    velocity.x = 0.0f;
    velocity.y = 0.0f;
    rotation = 0.0f;
    spriteAlpha = 1.0f;
    SetTotalStellarMass((float)particleCount);

    // Blue scheme (the same palette as the Milky Way).
    float c1R, c1G, c1B; HexColor(0x38BDF8, c1R, c1G, c1B); // electric cyan
    float c2R, c2G, c2B; HexColor(0x1D4ED8, c2R, c2G, c2B); // deep sapphire
    float pinkR, pinkG, pinkB; HexColor(0xEC4899, pinkR, pinkG, pinkB);
    float deepBlueR, deepBlueG, deepBlueB; HexColor(0x0369A1, deepBlueR, deepBlueG, deepBlueB);
    float violetR = 0.55f, violetG = 0.35f, violetB = 0.75f;
    float clusterR = 0.85f, clusterG = 0.93f, clusterB = 1.0f; // ice-blue
    int armCount = 2;
    float swirl = 1.0f;

    for (int i = 0; i < particleCount; i++)
    {
        // Interleaved layers: 15% bulge, 65% arms, 20% gas.
        int roll100 = i % 100;
        float starX = centreX;
        float starY = centreY;
        float svx = 0.0f;
        float svy = 0.0f;
        StarType type = BLUE;
        ColorF colour = ColorFloat(c1R, c1G, c1B, 1.0f);
        float size = 3.0f;
        float lum = 0.35f;
        int layer = 1;

        if (roll100 < 15)
        {
            // Layer 2: core bulge (sigma 15 px for a dwarf).
            float x = centreX + Gaussian() * 15.0f;
            float y = centreY + Gaussian() * 15.0f * 0.8f;
            float d = sqrtf((x - centreX) * (x - centreX) +
                            (y - centreY) * (y - centreY)) + 1.0f;
            float speed = CircularSpeedIntruder(d);
            float oa = atan2f(y - centreY, x - centreX);
            svx = -sinf(oa) * speed;
            svy = cosf(oa) * speed;
            if ((i % 2) == 0)
                colour = ColorFloat(1.0f, 0.92f, 0.78f, 1.0f);
            else
                colour = ColorFloat(0.75f, 0.92f, 1.0f, 1.0f);
            type = GOLD;
            size = 4.0f + Random01() * 3.0f;
            lum = 0.05f + Random01() * 0.03f;
            layer = 2;
            starX = x;
            starY = y;
        }
        else if (roll100 < 80)
        {
            // Layer 1: logarithmic spiral arms (2 arms).
            float r = radius * (0.05f + 0.95f * powf(Random01(), 0.7f));
            bool spur = (Random01() < 0.20f);
            int arm = i % armCount;
            float baseAngle = (float)arm * (2.0f * (float)M_PI / (float)armCount);
            if (spur) baseAngle += (float)M_PI / (float)armCount;
            float scatter = spur ? Gaussian() * 0.35f : Gaussian() * 0.18f;
            float angle = baseAngle + swirl * logf(r + 0.1f) + scatter;
            starX = centreX + r * cosf(angle);
            starY = centreY + r * sinf(angle);
            float speed = CircularSpeedIntruder(r);
            if (speed > MAX_STAR_SPEED) speed = MAX_STAR_SPEED;
            float oa = atan2f(starY - centreY, starX - centreX);
            svx = -sinf(oa) * speed;
            svy = cosf(oa) * speed;
            int roll = rand() % 100;
            if (roll < 55)
            {
                colour = ColorFloat(c1R, c1G, c1B, 1.0f);
                lum = 0.35f + Random01() * 0.20f;
                size = 6.0f + Random01() * 6.0f;
                type = BLUE;
            }
            else if (roll < 80)
            {
                colour = ColorFloat(c2R, c2G, c2B, 1.0f);
                lum = 0.35f + Random01() * 0.20f;
                size = 6.0f + Random01() * 6.0f;
                type = WHITE;
            }
            else
            {
                colour = ColorFloat(clusterR, clusterG, clusterB, 1.0f);
                lum = 0.80f + Random01() * 0.40f;
                size = 9.0f + Random01() * 6.0f;
                type = PINK;
            }
            float dim = 0.04f + 0.96f * powf(r / radius, 2.0f);
            float t = (r / radius - 0.75f) / 0.25f;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            float edgeFade = 1.0f - t * t * (3.0f - 2.0f * t);
            lum = lum * dim * edgeFade;
            layer = 1;
        }
        else
        {
            // Layer 0: ionized nebula gas.
            float r = radius * (0.15f + 1.0f * Random01());
            int arm = i % armCount;
            float baseAngle = (float)arm * (2.0f * (float)M_PI / (float)armCount);
            float angle = baseAngle + swirl * logf(r + 0.1f) + Gaussian() * 0.30f;
            starX = centreX + r * cosf(angle);
            starY = centreY + r * sinf(angle);
            float speed = CircularSpeedIntruder(r);
            if (speed > MAX_STAR_SPEED) speed = MAX_STAR_SPEED;
            float oa = atan2f(starY - centreY, starX - centreX);
            svx = -sinf(oa) * speed * 0.8f;
            svy = cosf(oa) * speed * 0.8f;
            int roll = rand() % 100;
            float cr, cg, cb;
            if (roll < 60) { cr = deepBlueR; cg = deepBlueG; cb = deepBlueB; }
            else if (roll < 85) { cr = violetR; cg = violetG; cb = violetB; }
            else { cr = pinkR; cg = pinkG; cb = pinkB; }
            colour = ColorFloat(cr, cg, cb, 1.0f);
            type = PINK;
            size = (24.0f + Random01() * 34.0f) * GAS_SCALE;
            float gt = (r / (radius * 1.15f) - 0.80f) / 0.20f;
            if (gt < 0.0f) gt = 0.0f;
            if (gt > 1.0f) gt = 1.0f;
            float gEdge = 1.0f - gt * gt * (3.0f - 2.0f * gt);
            float innerDim = 0.4f + 0.6f * (r / radius);
            lum = (0.15f + Random01() * 0.10f) * gEdge * innerDim;
            layer = 0;
        }

        particles[i] = StarParticle(starX, starY, svx, svy, colour, type, size);
        particles[i].SetLayer(layer);
        particles[i].SetLum(lum);
    }
}

void IntruderGalaxy::updatePhysics(float dt, float gravityStrength)
{
    // The core moves with the acceleration the engine set (the pull
    // of the two big cores). Velocity first, then position.
    velocity.x += accelX * dt;
    velocity.y += accelY * dt;
    position.x += velocity.x * dt;
    position.y += velocity.y * dt;
    rotation += 6.0f * dt;
    if (rotation >= 360.0f)
    {
        rotation -= 360.0f;
    }
    // The STARS are not moved here. They live in the GPU field and
    // the compute shader pulls every one of them toward all three
    // cores at once (GpuRenderer::StepPhysics). The old per-star CPU
    // loop (with its SetGravityBodies list) is gone: the GPU does
    // 25,000 stars in parallel, and the physics is identical.
    UpdateKineticEnergy();
}

void IntruderGalaxy::render(float zoom, Vec2 pan)
{
    // The stars live on the GPU (SSBO). This just draws this
    // galaxy's range of the field. The zoom and pan are already in
    // the renderer (the engine calls SetCamera every frame).
    (void)zoom;
    (void)pan;
    g_renderer.DrawGalaxyRange(gpuStart, particleCount);
}

void IntruderGalaxy::renderSprite(float zoom, Vec2 pan)
{
    if (pictureTexture == 0 || spriteAlpha <= 0.0f)
    {
        return;
    }
    // WORLD coordinates and WORLD size: the renderer applies the
    // camera (zoom/pan) itself inside DrawPicture.
    (void)zoom;
    (void)pan;
    float size = radius * 2.36f;
    g_renderer.DrawPicture(pictureTexture, position.x, position.y, size,
                           rotation, spriteAlpha * luminosity);
}
