// LuminousEmitter.cpp
// Author: Mashhood Ali
#include "LuminousEmitter.h"
#include "GpuRenderer.h"

LuminousEmitter::LuminousEmitter()
    : CelestialBody(), pictureTexture(0), luminosity(1.0f)
{
}

LuminousEmitter::LuminousEmitter(GLuint texture, float startLuminosity)
    : CelestialBody(), pictureTexture(texture), luminosity(startLuminosity)
{
}

void LuminousEmitter::updatePhysics(float dt, float gravityStrength)
{
    // Light has no motion of its own. Just keep the energy current.
    UpdateKineticEnergy();
}

void LuminousEmitter::render(float zoom, Vec2 pan)
{
    // Intentionally empty, for the same reason as
    // GravitationalCore::render: the GPU bulge layer plus the galaxy
    // picture already carry the core's glow, and one more bright
    // point on top would blow the centre out into a white disc.
    (void)zoom;
    (void)pan;
}

void LuminousEmitter::renderSprite(float zoom, Vec2 pan)
{
    if (pictureTexture == 0)
    {
        return;
    }
    // WORLD coordinates and WORLD size: the renderer applies the
    // camera (zoom/pan) itself inside DrawPicture, so the zoom and
    // pan parameters are not used here (the signature is fixed by
    // the base class).
    (void)zoom;
    (void)pan;
    float size = radius * 2.36f;
    g_renderer.DrawPicture(pictureTexture, position.x, position.y, size,
                           0.0f, luminosity);
}
