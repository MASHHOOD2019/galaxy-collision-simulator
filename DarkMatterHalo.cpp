// DarkMatterHalo.cpp
// Author: Mashhood Ali
#include "DarkMatterHalo.h"
#include "GpuRenderer.h"
#include "Physics.h"
#include <cstddef>

DarkMatterHalo::DarkMatterHalo()
    : CelestialBody(), target(NULL), enabled(true)
{
}

DarkMatterHalo::DarkMatterHalo(const char* startName, float startRadius)
    : CelestialBody(0.0f, 0.0f, 0.0f, 0.0f, CORE_MASS * 0.5f, startRadius, startName),
      target(NULL), enabled(true)
{
}

void DarkMatterHalo::updatePhysics(float dt, float gravityStrength)
{
    // The halo sits exactly on its galaxy's core and moves with it.
    // Its mass is half the core mass (so core + halo = 1.5x core).
    // When the checkbox is off, the halo has no mass: it pulls
    // nothing and its rings are hidden.
    if (target != NULL)
    {
        position.x = target->GetX();
        position.y = target->GetY();
        velocity.x = target->GetVx();
        velocity.y = target->GetVy();
    }
    if (enabled)
    {
        mass = CORE_MASS * 0.5f;
    }
    else
    {
        mass = 0.0f;
    }
    UpdateKineticEnergy();
}

void DarkMatterHalo::renderSprite(float zoom, Vec2 pan)
{
    if (!enabled)
    {
        return;
    }
    // One faint thin ring, at the galaxy radius, hugging the disk.
    // Faint blue-white (alpha 0.08), so it reads as a halo and not
    // as a solid object. A second ring at 1.5x the radius was wider
    // than the disk and read as a giant geometric circle crossing
    // the whole viewport, so it is gone.
    (void)zoom;
    (void)pan;
    ColorF ring = ColorFloat(0.55f, 0.75f, 1.0f, 0.08f);
    g_renderer.DrawCircleOutline(position.x, position.y, radius, ring);
}
