// AstrophysicsAuditor.h
// Author: Mashhood Ali
// A friend class of CelestialBody: the ONLY class allowed to read a
// body's private energy and mass numbers. The engine asks the auditor
// for the numbers the HUD shows (kinetic energy, potential energy,
// total stellar mass). A friend is used on purpose: the numbers are
// private so no other code can change them, but the auditor needs to
// read them to report them. This is the textbook use of friendship.
#ifndef ASTROPHYSICS_AUDITOR_H
#define ASTROPHYSICS_AUDITOR_H

#include "CelestialBody.h"

class AstrophysicsAuditor
{
public:
    AstrophysicsAuditor();

    // Kinetic energy = 0.5 * mass * speed^2 (private, read via friendship).
    static float GetKineticEnergy(CelestialBody* body);
    // Potential energy, set by the engine from the pair distances.
    static float GetPotentialEnergy(CelestialBody* body);
    // Total mass of all the stars a body holds.
    static float GetTotalStellarMass(CelestialBody* body);
    // Total energy = kinetic + potential. A bound system is negative.
    static float GetTotalEnergy(CelestialBody* body);
};

#endif
