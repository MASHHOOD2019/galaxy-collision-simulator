// CelestialBody.cpp
// Author: Mashhood Ali
#include "CelestialBody.h"
#include <math.h>

// The one and only copy of the body counter. Starts at zero.
int CelestialBody::totalBodies = 0;

CelestialBody::CelestialBody()
    : mass(0.0f), radius(0.0f),
      accelX(0.0f), accelY(0.0f),
      kineticEnergy(0.0f), potentialEnergy(0.0f), totalStellarMass(0.0f)
{
    position.x = 0.0f;
    position.y = 0.0f;
    velocity.x = 0.0f;
    velocity.y = 0.0f;
    viewCentre.x = 0.0f;
    viewCentre.y = 0.0f;
    name[0] = '\0';
    totalBodies++;
}

CelestialBody::CelestialBody(float startX, float startY, float startVx, float startVy,
                             float startMass, float startRadius, const char* startName)
    : mass(startMass), radius(startRadius),
      accelX(0.0f), accelY(0.0f),
      kineticEnergy(0.0f), potentialEnergy(0.0f), totalStellarMass(0.0f)
{
    position.x = startX;
    position.y = startY;
    velocity.x = startVx;
    velocity.y = startVy;
    viewCentre.x = 0.0f;
    viewCentre.y = 0.0f;
    totalBodies++;
    SetName(startName);
}

CelestialBody::~CelestialBody()
{
    totalBodies--;
}

void CelestialBody::SetName(const char* newName)
{
    // Copy safely: never write past the end of the name buffer.
    int i = 0;
    while (newName[i] != '\0' && i < 31)
    {
        name[i] = newName[i];
        i++;
    }
    name[i] = '\0';
}

void CelestialBody::UpdateKineticEnergy()
{
    // Kinetic energy = half the mass times the speed squared.
    kineticEnergy = 0.5f * mass *
        (velocity.x * velocity.x + velocity.y * velocity.y);
}

Vec2 CelestialBody::ApplyCamera(float px, float py, float zoom, Vec2 pan) const
{
    // Zoom about the middle of the view, then shift by the pan.
    Vec2 out;
    out.x = (px - viewCentre.x) * zoom + viewCentre.x + pan.x;
    out.y = (py - viewCentre.y) * zoom + viewCentre.y + pan.y;
    return out;
}
