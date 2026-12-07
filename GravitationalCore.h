// GravitationalCore.h
// Author: Mashhood Ali
// A massive gravitational core: the heavy centre of a galaxy that
// pulls everything toward it. This is one half of the diamond:
// IntruderGalaxy inherits from GravitationalCore (the mass side) and
// from LuminousEmitter (the light side). Both inherit VIRTUALLY from
// CelestialBody, so the intruder has exactly one CelestialBody.
// The core's mass is what the N-body gravity uses.
#ifndef GRAVITATIONAL_CORE_H
#define GRAVITATIONAL_CORE_H

#include "CelestialBody.h"

class GravitationalCore : virtual public CelestialBody
{
protected:
    float coreMass; // the mass that pulls other bodies (simulation units)

public:
    GravitationalCore();
    GravitationalCore(float startMass);

    float GetCoreMass() const { return coreMass; }
    void SetCoreMass(float m) { coreMass = m; mass = m; }

    // A core moves like a point mass: velocity first, then position,
    // using the acceleration the engine set.
    void updatePhysics(float dt, float gravityStrength);

    // Draw a small bright glow at the core (a few bright star points).
    void render(float zoom, Vec2 pan);

    const char* getBodyType() const { return "GravitationalCore"; }
};

#endif
