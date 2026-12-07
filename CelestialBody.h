// CelestialBody.h
// Author: Mashhood Ali
// Abstract base class for everything in the simulation that has a
// position, a velocity and a mass: galaxies, dark matter halos and
// the intruder galaxy. The engine owns them through CelestialBody*
// pointers in a fixed array and calls their virtual methods.
//
// The diamond problem is solved here by VIRTUAL inheritance: both
// GravitationalCore and LuminousEmitter inherit virtually from this
// class, so an IntruderGalaxy (which inherits from both) has exactly
// ONE CelestialBody subobject, with no ambiguity.
//
// AstrophysicsAuditor is a friend class: it alone may read the
// private energy and mass numbers, for the HUD readouts.
#ifndef CELESTIAL_BODY_H
#define CELESTIAL_BODY_H

#include "Types.h"

class AstrophysicsAuditor;

class CelestialBody
{
protected:
    Vec2 position; // position in pixels, in the centre view
    Vec2 velocity; // velocity in pixels per second
    float mass;    // in simulation units (see Physics.h)
    float radius;  // in pixels
    float accelX;  // outside acceleration, set by the engine each step
    float accelY;  // (the pull of the other bodies, N-body style)
    char name[32]; // e.g. "Milky Way"
    Vec2 viewCentre; // middle of the centre view, in view pixels
                     // (the camera zooms about this point)

    // Recompute the kinetic energy from the current velocity and mass.
    // Called at the end of updatePhysics by every derived class.
    void UpdateKineticEnergy();
    void SetTotalStellarMass(float m) { totalStellarMass = m; }
    void SetPotentialEnergy(float pe) { potentialEnergy = pe; }

    // Camera transform: where a view point appears on screen at this
    // zoom and pan. Zoom works about the middle of the view, so the
    // galaxies stay centred while zooming; pan just shifts the view.
    Vec2 ApplyCamera(float px, float py, float zoom, Vec2 pan) const;

private:
    float kineticEnergy;    // 0.5 * mass * speed^2, in simulation units
    float potentialEnergy;  // set by the engine from the pair distances
    float totalStellarMass; // mass of all the stars this body holds

    // Only the auditor may read the private energy and mass numbers.
    friend class AstrophysicsAuditor;

public:
    // How many CelestialBody objects exist right now. Defined in
    // CelestialBody.cpp. Goes up in the constructor, down in the
    // destructor, so the engine can prove nothing leaked.
    static int totalBodies;

    CelestialBody();
    CelestialBody(float startX, float startY, float startVx, float startVy,
                  float startMass, float startRadius, const char* startName);
    virtual ~CelestialBody();

    // Move this body one physics step. gravityStrength is the gravity
    // slider value in G (0.10 - 2.00). Each body type does its own
    // motion here: a galaxy moves its core and its stars, a halo
    // follows its galaxy.
    virtual void updatePhysics(float dt, float gravityStrength) = 0;

    // Draw this body's stars into the current render target (the trail
    // framebuffer). zoom is the camera zoom (1.0 = normal), pan is the
    // camera pan offset in pixels. Positions are drawn at
    // (x - centre) * zoom + centre + pan, so the camera zooms about
    // the middle of the view.
    virtual void render(float zoom, Vec2 pan) = 0;

    // Draw this body's photorealistic picture into the current render
    // target (the scene framebuffer). Empty by default: only galaxies
    // that have a picture override it. Halos have no picture.
    virtual void renderSprite(float zoom, Vec2 pan) { }

    // Which kind of body this is, as a readable word
    // ("SpiralGalaxy", "DarkMatterHalo", "IntruderGalaxy"). Used by
    // the Galaxy Selector inspector to say what it is looking at.
    virtual const char* getBodyType() const = 0;

    float GetX() const { return position.x; }
    float GetY() const { return position.y; }
    float GetVx() const { return velocity.x; }
    float GetVy() const { return velocity.y; }
    float GetMass() const { return mass; }
    float GetRadius() const { return radius; }
    const char* GetName() const { return name; }

    void SetPosition(float newX, float newY)
    {
        position.x = newX;
        position.y = newY;
    }
    void SetVelocity(float newVx, float newVy)
    {
        velocity.x = newVx;
        velocity.y = newVy;
    }
    void SetMass(float newMass) { mass = newMass; }
    void SetName(const char* newName);
    void SetAcceleration(float ax, float ay) { accelX = ax; accelY = ay; }
    void SetViewCentre(float cx, float cy)
    {
        viewCentre.x = cx;
        viewCentre.y = cy;
    }
};

#endif
