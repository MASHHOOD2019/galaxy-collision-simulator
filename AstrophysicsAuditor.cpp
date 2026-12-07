// AstrophysicsAuditor.cpp
// Author: Mashhood Ali
#include "AstrophysicsAuditor.h"
#include <cstddef>

AstrophysicsAuditor::AstrophysicsAuditor()
{
}

float AstrophysicsAuditor::GetKineticEnergy(CelestialBody* body)
{
    if (body == NULL)
    {
        return 0.0f;
    }
    // kineticEnergy is private: only this friend class may read it.
    return body->kineticEnergy;
}

float AstrophysicsAuditor::GetPotentialEnergy(CelestialBody* body)
{
    if (body == NULL)
    {
        return 0.0f;
    }
    return body->potentialEnergy;
}

float AstrophysicsAuditor::GetTotalStellarMass(CelestialBody* body)
{
    if (body == NULL)
    {
        return 0.0f;
    }
    return body->totalStellarMass;
}

float AstrophysicsAuditor::GetTotalEnergy(CelestialBody* body)
{
    if (body == NULL)
    {
        return 0.0f;
    }
    return body->kineticEnergy + body->potentialEnergy;
}
