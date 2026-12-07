// StarParticle.h
// Author: Mashhood Ali
// One star particle in a galaxy. A star is a test particle: it feels
// the pull of the galaxy cores, but it does not pull anything itself.
// (Restricted N-body, Toomre & Toomre 1972.) The renderer draws it as
// a soft round glow (a GL_POINT with radial falloff), never a hard
// circle or a dot: the soft glow is what makes light accumulate pixel
// by pixel where particles are dense.
#ifndef STAR_PARTICLE_H
#define STAR_PARTICLE_H

#include "Types.h"

// Classic enum (not enum class) for the particle type.
// The type decides the colour and the glow size when drawn.
enum StarType
{
    BLUE,  // young, hot star in a spiral arm
    WHITE, // bright white star, in arms and in the bulge
    GOLD,  // older, Sun-like star, mostly in the bulge
    PINK   // pink gas cloud / star-forming region, not a star
};

class StarParticle
{
protected:
    float x;    // position in pixels, in the centre view
    float y;
    float vx;   // velocity in pixels per second
    float vy;
    float mass; // only used by cores; stars are massless test particles

private:
    ColorF color;  // the colour the particle is drawn with (0.0-1.0),
                   // in LINEAR HDR light (see InitSpiralArms)
    StarType type; // BLUE, WHITE, GOLD or PINK
    float size;    // glow size in pixels when drawn
    int layer;     // GPU layer: 0 = nebula gas, 1 = spiral-arm star,
                   // 2 = core bulge (the compute shader reads this)
    float lum;     // luminance weight: how bright this star shines
                   // (the vertex shader multiplies the colour by it)

public:
    StarParticle();
    StarParticle(float startX, float startY, float startVx, float startVy,
                 ColorF starColor, StarType starType, float starSize);
    virtual ~StarParticle();

    // Semi-implicit Euler: velocity first, then position.
    // Velocity first keeps orbits stable; position first would make
    // the galaxy slowly fly apart.
    virtual void Update(float ax, float ay, float dt);

    float GetX() const { return x; }
    float GetY() const { return y; }
    float GetVx() const { return vx; }
    float GetVy() const { return vy; }
    float GetMass() const { return mass; }
    ColorF GetColor() const { return color; }
    StarType GetType() const { return type; }
    float GetSize() const { return size; }
    int GetLayer() const { return layer; }
    float GetLum() const { return lum; }

    void SetPosition(float newX, float newY) { x = newX; y = newY; }
    void SetVelocity(float newVx, float newVy) { vx = newVx; vy = newVy; }
    void SetColor(ColorF newColor) { color = newColor; }
    void SetType(StarType newType) { type = newType; }
    void SetSize(float newSize) { size = newSize; }
    void SetMass(float newMass) { mass = newMass; }
    void SetLayer(int newLayer) { layer = newLayer; }
    void SetLum(float newLum) { lum = newLum; }
};

#endif
