// GravitationalCore.cpp
// Author: Mashhood Ali
#include "GravitationalCore.h"
#include "GpuRenderer.h"

GravitationalCore::GravitationalCore()
    : CelestialBody(), coreMass(0.0f)
{
}

GravitationalCore::GravitationalCore(float startMass)
    : CelestialBody(), coreMass(startMass)
{
    mass = startMass;
}

void GravitationalCore::updatePhysics(float dt, float gravityStrength)
{
    // A point mass: velocity first (semi-implicit Euler), then position.
    velocity.x += accelX * dt;
    velocity.y += accelY * dt;
    position.x += velocity.x * dt;
    position.y += velocity.y * dt;
    UpdateKineticEnergy();
}

void GravitationalCore::render(float zoom, Vec2 pan)
{
    // Intentionally empty. The core's light is already in the GPU
    // particle field: the bulge layer (a dense cluster of warm
    // white-gold stars at the centre) plus the galaxy picture give
    // the core its glow. Drawing one more bright point on top of
    // that would blow the centre out into a white disc, which is
    // exactly the defect the Phase 1 proof fixed. The signature is
    // fixed by the base class.
    (void)zoom;
    (void)pan;
}
