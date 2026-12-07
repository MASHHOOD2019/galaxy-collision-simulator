// SpiralGalaxy.cpp
// Author: Mashhood Ali
// The generation recipe below is the Phase 1 verified one
// (proof_compute2.cpp, GenerateGalaxy): the same palettes, the same
// three layers, the same speeds. It was tuned over many proof runs
// so the core is a small glowing knot (never a white disc or a black
// hole), the arms are crisp filaments with bright clusters ON them,
// and the gas is a soft halo that stretches into the bridge and the
// tails. The only change from the proof: the three layers are
// INTERLEAVED in the array, so any prefix of it (the Star Count
// slider uses a prefix) keeps the same 15/65/20 mix.
#include "SpiralGalaxy.h"
#include "GpuRenderer.h"
#include "Physics.h"
#include <math.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Random number from 0.0 to 1.0 (helper, only used in this file).
static float Random01()
{
    return (float)rand() / (float)RAND_MAX;
}

// Gaussian random (Box-Muller), mean 0, standard deviation 1.
static float Gaussian()
{
    float u1 = Random01();
    float u2 = Random01();
    if (u1 < 1e-6f) u1 = 1e-6f;
    return sqrtf(-2.0f * logf(u1)) * cosf(2.0f * (float)M_PI * u2);
}

// sRGB (0-1) to linear light. The SSBO holds linear HDR colors.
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

// Circular orbit speed that EXACTLY matches the compute shader's
// softened gravity (a = G*M*r / (r^2+eps^2)^1.5). Setting v^2/r = a
// gives v = sqrt(G*M) * r / (r^2+eps^2)^0.75. The naive
// sqrt(G*M/(r+eps)) OVERESTIMATES the speed at small r, so the inner
// stars flew outward and evacuated the centre into a black hole.
// This formula goes to 0 at r=0 (no singularity) and converges to
// sqrt(G*M/r) at large r.
static float CircularSpeed(float r)
{
    float r2 = r * r + SOFTENING * SOFTENING;
    return sqrtf(GRAVITY * CORE_MASS * r * r / (r2 * sqrtf(r2)));
}

SpiralGalaxy::SpiralGalaxy()
    : CelestialBody(), particleCount(0), armCount(4), spinDirection(1.0f),
      rotation(0.0f), scheme(BLUE_SCHEME), galaxyTexture(0),
      spriteScale(2.36f), spriteAlpha(1.0f),
      coreColor(ColorFloat(0.31f, 0.76f, 0.97f, 1.0f)),
      gpuStart(0)
{
}

SpiralGalaxy::SpiralGalaxy(const char* name, GalaxyColor colorScheme,
                           float startX, float startY, GLuint texture)
    : CelestialBody(startX, startY, 0.0f, 0.0f, CORE_MASS, GALAXY_RADIUS, name),
      particleCount(0), armCount(4), spinDirection(1.0f),
      rotation(0.0f), scheme(colorScheme), galaxyTexture(texture),
      spriteScale(2.36f), spriteAlpha(1.0f),
      coreColor(colorScheme == BLUE_SCHEME
                    ? ColorFloat(0.31f, 0.76f, 0.97f, 1.0f)
                    : ColorFloat(0.96f, 0.73f, 0.26f, 1.0f)),
      gpuStart(0)
{
}

void SpiralGalaxy::InitSpiralArms(float centreX, float centreY, float galaxyRadius,
                                  int count, int arms, float spinDir)
{
    radius = galaxyRadius;
    armCount = arms;
    spinDirection = spinDir;

    // Never build more stars than the fixed array can hold.
    if (count > STARS_PER_GALAXY)
    {
        count = STARS_PER_GALAXY;
    }
    if (count < 0)
    {
        count = 0;
    }
    particleCount = count;

    // The core sits in the middle, still at first. The engine gives
    // it its starting speed after both galaxies are built.
    position.x = centreX;
    position.y = centreY;
    velocity.x = 0.0f;
    velocity.y = 0.0f;
    rotation = 0.0f;
    spriteAlpha = 1.0f;

    // Total stellar mass = one unit per star (each particle has mass 1).
    SetTotalStellarMass((float)particleCount);

    // Palettes (exact hex from the design, sRGB -> linear).
    float c1R, c1G, c1B; // primary arm color
    float c2R, c2G, c2B; // secondary arm color
    float pinkR, pinkG, pinkB; HexColor(0xEC4899, pinkR, pinkG, pinkB);
    float deepBlueR, deepBlueG, deepBlueB; HexColor(0x0369A1, deepBlueR, deepBlueG, deepBlueB);
    float violetR = 0.55f, violetG = 0.35f, violetB = 0.75f;
    float clusterR, clusterG, clusterB; // bright cluster color
    if (scheme == GOLD_SCHEME)
    {
        HexColor(0xF59E0B, c1R, c1G, c1B); // amber-gold
        HexColor(0xFDE68A, c2R, c2G, c2B); // champagne-gold
        clusterR = pinkR; clusterG = pinkG; clusterB = pinkB;
    }
    else
    {
        HexColor(0x38BDF8, c1R, c1G, c1B); // electric cyan
        HexColor(0x1D4ED8, c2R, c2G, c2B); // deep sapphire
        clusterR = 0.85f; clusterG = 0.93f; clusterB = 1.0f; // ice-blue
    }

    float swirl = 1.0f; // logarithmic spiral tightness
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
            // --- Layer 2: Galactic Core Bulge (dense, SMALL) ---
            // Sigma 35 px: a BROAD, DENSE, BRIGHT, warm white-gold
            // nucleus that GLOWS across ~70 px and BLENDS into the
            // inner arms. A narrower bulge left a dark gap between
            // the core and the arms, and the dense inner arms then
            // read as a bright RING around a dark centre.
            float x = centreX + Gaussian() * 35.0f;
            float y = centreY + Gaussian() * 35.0f * 0.8f;
            float d = sqrtf((x - centreX) * (x - centreX) +
                            (y - centreY) * (y - centreY)) + 1.0f;
            float speed = CircularSpeed(d);
            float oa = atan2f(y - centreY, x - centreX);
            svx = -sinf(oa) * speed * spinDirection;
            svy = cosf(oa) * speed * spinDirection;
            // Warm white-gold / cyan-white, alternating.
            if ((i % 2) == 0)
                colour = ColorFloat(1.0f, 0.92f, 0.78f, 1.0f);
            else
                colour = ColorFloat(0.75f, 0.92f, 1.0f, 1.0f);
            type = GOLD;
            // 4-7 px: a soft glowing disc, never a single-pixel square.
            size = 4.0f + Random01() * 3.0f;
            // BRIGHT per star: the bulge is a dense glowing nucleus.
            lum = 0.05f + Random01() * 0.03f;
            layer = 2;
            starX = x;
            starY = y;
        }
        else if (roll100 < 80)
        {
            // --- Layer 1: Logarithmic Spiral Arms ---
            // angle = armIndex * (2*PI / numArms)
            //         + swirl * log(r + 0.1) + gaussianScatter.
            // 20% go to secondary SPURS between the main arms.
            // Radius biased outward (pow 0.7): a UNIFORM radius
            // piles stars up at small r (density ~ 1/r), and the
            // dense inner arms then read as a bright RING around
            // the core. Biasing outward thins the inner arms so no
            // ring forms; the wider, brighter bulge now carries the
            // light near the centre instead.
            float r = radius * (0.05f + 0.95f * powf(Random01(), 0.7f));
            bool spur = (Random01() < 0.20f);
            int arm = i % armCount;
            float baseAngle = (float)arm * (2.0f * (float)M_PI / (float)armCount);
            if (spur) baseAngle += (float)M_PI / (float)armCount;
            float scatter = spur ? Gaussian() * 0.35f : Gaussian() * 0.18f;
            float angle = baseAngle + swirl * logf(r + 0.1f) + scatter;
            starX = centreX + r * cosf(angle);
            starY = centreY + r * sinf(angle);
            float speed = CircularSpeed(r);
            if (speed > MAX_STAR_SPEED) speed = MAX_STAR_SPEED;
            float oa = atan2f(starY - centreY, starX - centreX);
            svx = -sinf(oa) * speed * spinDirection;
            svy = cosf(oa) * speed * spinDirection;
            // BIG and BRIGHT on purpose: the stars must read clearly
            // at phone size. Arm stars use the large end of the
            // 2-9 px range; clusters are bigger and brighter still.
            int roll = rand() % 100;
            if (roll < 55)
            {
                colour = ColorFloat(c1R, c1G, c1B, 1.0f);
                lum = 0.35f + Random01() * 0.20f;
                size = 6.0f + Random01() * 6.0f; // 6-12 px
                type = BLUE;
            }
            else if (roll < 80)
            {
                colour = ColorFloat(c2R, c2G, c2B, 1.0f);
                lum = 0.35f + Random01() * 0.20f;
                size = 6.0f + Random01() * 6.0f;
                type = (scheme == GOLD_SCHEME) ? GOLD : WHITE;
            }
            else
            {
                // Bright cluster: bigger and brighter, ON the arm.
                colour = ColorFloat(clusterR, clusterG, clusterB, 1.0f);
                lum = 0.80f + Random01() * 0.40f;
                size = 9.0f + Random01() * 6.0f; // 9-15 px
                type = PINK;
            }
            // Dimmer near the centre, brighter outward: the inner
            // arms are dense and fast, so without this their light
            // piles up white at the core (bright white RINGS around
            // the core). The falloff is strong and curved (r/R
            // squared): the very inner arms are only ~4% as bright
            // as the outer ones.
            float dim = 0.04f + 0.96f * powf(r / radius, 2.0f);
            // SOFT EDGE: the disc must dissolve into black, never
            // end in a hard visible circle. Fade the outer 25% of
            // the arms to zero so there is no boundary anywhere.
            float t = (r / radius - 0.75f) / 0.25f;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            float edgeFade = 1.0f - t * t * (3.0f - 2.0f * t);
            lum = lum * dim * edgeFade;
            layer = 1;
        }
        else
        {
            // --- Layer 0: Ionized Nebula & Tidal Gas ---
            // Large, ultra-faint, soft clouds. Pink/magenta H-II
            // knots, violet-rose, deep cosmic blue. Spread wider
            // than the arms (to 1.15R) with big scatter, so the gas
            // is a soft halo around the crisp arms. The low-mass
            // pink gas is what gets pulled into the bridge and the
            // tidal tails.
            float r = radius * (0.15f + 1.0f * Random01());
            int arm = i % armCount;
            float baseAngle = (float)arm * (2.0f * (float)M_PI / (float)armCount);
            float angle = baseAngle + swirl * logf(r + 0.1f) + Gaussian() * 0.30f;
            starX = centreX + r * cosf(angle);
            starY = centreY + r * sinf(angle);
            float speed = CircularSpeed(r);
            if (speed > MAX_STAR_SPEED) speed = MAX_STAR_SPEED;
            float oa = atan2f(starY - centreY, starX - centreX);
            // Gas drifts slower than the stars (it is spread out).
            svx = -sinf(oa) * speed * 0.8f * spinDirection;
            svy = cosf(oa) * speed * 0.8f * spinDirection;
            int roll = rand() % 100;
            float cr, cg, cb;
            if (scheme == GOLD_SCHEME)
            {
                // Andromeda: pink/magenta H-II knots dominate.
                if (roll < 45) { cr = pinkR; cg = pinkG; cb = pinkB; }
                else if (roll < 75) { cr = violetR; cg = violetG; cb = violetB; }
                else { cr = deepBlueR; cg = deepBlueG; cb = deepBlueB; }
            }
            else
            {
                // Milky Way: the gas is mostly deep cosmic blue, so
                // the galaxy reads BLUE. Pink is only an accent here.
                if (roll < 60) { cr = deepBlueR; cg = deepBlueG; cb = deepBlueB; }
                else if (roll < 85) { cr = violetR; cg = violetG; cb = violetB; }
                else { cr = pinkR; cg = pinkG; cb = pinkB; }
            }
            colour = ColorFloat(cr, cg, cb, 1.0f);
            type = PINK;
            size = (24.0f + Random01() * 34.0f) * GAS_SCALE;
            // SOFT EDGE: fade the outer gas to zero so the halo
            // dissolves into black instead of ending in a hard circle.
            float gt = (r / (radius * 1.15f) - 0.80f) / 0.20f;
            if (gt < 0.0f) gt = 0.0f;
            if (gt > 1.0f) gt = 1.0f;
            float gEdge = 1.0f - gt * gt * (3.0f - 2.0f * gt);
            // INNER DIM: gas near the core is dimmed, so it cannot
            // pile up into a faint pink RING around the blue core.
            float innerDim = 0.4f + 0.6f * (r / radius);
            lum = (0.15f + Random01() * 0.10f) * gEdge * innerDim;
            layer = 0;
        }

        particles[i] = StarParticle(starX, starY, svx, svy, colour, type, size);
        particles[i].SetLayer(layer);
        particles[i].SetLum(lum);
    }
}

void SpiralGalaxy::updatePhysics(float dt, float gravityStrength)
{
    // Step 1: the core moves with the acceleration the engine set
    // (the pull of the other bodies, N-body style). Velocity first.
    velocity.x += accelX * dt;
    velocity.y += accelY * dt;
    position.x += velocity.x * dt;
    position.y += velocity.y * dt;

    // Slow spin of the galaxy picture: 6 degrees per simulation
    // second, in the galaxy's spin direction. The picture turns with
    // the disk instead of sitting still like a sticker.
    rotation += spinDirection * 6.0f * dt;
    if (rotation >= 360.0f)
    {
        rotation -= 360.0f;
    }
    if (rotation < 0.0f)
    {
        rotation += 360.0f;
    }

    // Step 2: the STARS are NOT moved here. They live in the GPU
    // field (SSBO) and the compute shader pulls every one of them
    // toward the cores (GpuRenderer::StepPhysics). Moving 100,000
    // stars on the CPU every step would be far too slow; the GPU
    // does them all in parallel. This is the restricted N-body
    // model: stars pull nothing, they only get pulled.

    UpdateKineticEnergy();
}

void SpiralGalaxy::render(float zoom, Vec2 pan)
{
    // The stars live on the GPU (SSBO). This just draws this
    // galaxy's range of the field. The zoom and pan are already in
    // the renderer (the engine calls SetCamera every frame), so the
    // parameters are not needed here; the signature is fixed by the
    // base class.
    (void)zoom;
    (void)pan;
    g_renderer.DrawGalaxyRange(gpuStart, particleCount);
}

void SpiralGalaxy::renderSprite(float zoom, Vec2 pan)
{
    if (galaxyTexture == 0 || spriteAlpha <= 0.0f)
    {
        return;
    }
    // WORLD coordinates and WORLD size: the renderer applies the
    // camera (zoom/pan) itself inside DrawPicture, so the zoom and
    // pan parameters are not used here (the signature is fixed by
    // the base class). The picture is drawn a little wider than the
    // star disk (radius * scale): the spiral fills about 85% of the
    // square picture, so at scale 2.36 the picture's spiral lines
    // up with the stars' spiral. The full picture is used, never a
    // downscaled copy. The picture is centred on the core and turns
    // about its own centre.
    (void)zoom;
    (void)pan;
    float size = radius * spriteScale;
    g_renderer.DrawPicture(galaxyTexture, position.x, position.y, size,
                           rotation, spriteAlpha);
}

void SpiralGalaxy::renderSpriteAt(float cx, float cy, float scaleMul, float alphaMul)
{
    if (galaxyTexture == 0 || spriteAlpha <= 0.0f)
    {
        return;
    }
    float size = radius * spriteScale * scaleMul;
    float alpha = spriteAlpha * alphaMul;
    if (alpha > 1.0f) alpha = 1.0f;
    if (alpha <= 0.0f) return;
    g_renderer.DrawPicture(galaxyTexture, cx, cy, size, rotation, alpha);
}

void SpiralGalaxy::ShiftX(float dx)
{
    position.x += dx;
    for (int i = 0; i < particleCount; i++)
    {
        particles[i].SetPosition(particles[i].GetX() + dx,
                                 particles[i].GetY());
    }
}
