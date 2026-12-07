// DarkMatterHalo.h
// Author: Mashhood Ali
// The dark matter halo around a galaxy. Dark matter cannot be seen,
// but its gravity holds the galaxy together: a galaxy with its halo
// has 1.5x the core mass (the halo adds half a core mass). When the
// "Dark Matter Halo" checkbox is on, the halo pulls the stars and
// draws three faint thin rings so the player can see where it is.
// The halo follows its galaxy: the engine sets its position to the
// galaxy's core every step.
#ifndef DARK_MATTER_HALO_H
#define DARK_MATTER_HALO_H

#include "CelestialBody.h"

class DarkMatterHalo : public CelestialBody
{
private:
    CelestialBody* target; // the galaxy this halo belongs to (not owned)
    bool enabled;          // the checkbox: on = halo pulls and shows rings

public:
    DarkMatterHalo();
    DarkMatterHalo(const char* startName, float startRadius);

    void SetTarget(CelestialBody* galaxy) { target = galaxy; }
    void SetEnabled(bool on) { enabled = on; }
    bool IsEnabled() const { return enabled; }

    // Follow the target galaxy and set the halo mass. The halo mass
    // is half the core mass, so the total (core + halo) is 1.5x.
    void updatePhysics(float dt, float gravityStrength);

    // The halo has no stars, so render() does nothing. The rings are
    // drawn by renderSprite (which is really "draw the halo picture").
    void render(float zoom, Vec2 pan) { }

    // Draw three faint thin rings around the galaxy, at 1.0x, 1.5x
    // and 2.0x the galaxy radius. Only when enabled.
    void renderSprite(float zoom, Vec2 pan);

    const char* getBodyType() const { return "DarkMatterHalo"; }
};

#endif
