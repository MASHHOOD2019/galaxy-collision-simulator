// StarParticle.cpp
// Author: Mashhood Ali
#include "StarParticle.h"
#include "Physics.h"
#include <math.h>

StarParticle::StarParticle()
    : x(0.0f), y(0.0f), vx(0.0f), vy(0.0f), mass(1.0f),
      color(ColorFloat(1.0f, 1.0f, 1.0f, 1.0f)), type(BLUE), size(3.0f),
      layer(1), lum(0.35f)
{
}

StarParticle::StarParticle(float startX, float startY, float startVx, float startVy,
                           ColorF starColor, StarType starType, float starSize)
    : x(startX), y(startY), vx(startVx), vy(startVy), mass(1.0f),
      color(starColor), type(starType), size(starSize),
      layer(1), lum(0.35f)
{
}

StarParticle::~StarParticle()
{
    // Nothing to free: a particle owns no memory, only plain numbers.
}

void StarParticle::Update(float ax, float ay, float dt)
{
    // Step 1: velocity first (semi-implicit Euler).
    vx += ax * dt;
    vy += ay * dt;

    // Step 2: cap the speed so no particle can ever run away to infinity.
    float speed = sqrtf(vx * vx + vy * vy);
    if (speed > MAX_STAR_SPEED)
    {
        vx = vx / speed * MAX_STAR_SPEED;
        vy = vy / speed * MAX_STAR_SPEED;
    }

    // Step 3: position, using the NEW velocity.
    x += vx * dt;
    y += vy * dt;
}
