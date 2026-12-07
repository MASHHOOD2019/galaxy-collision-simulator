// LuminousEmitter.h
// Author: Mashhood Ali
// Something that shines: the light side of a galaxy. This is the
// other half of the diamond: IntruderGalaxy inherits from
// LuminousEmitter (the light side) and from GravitationalCore (the
// mass side). Both inherit VIRTUALLY from CelestialBody, so the
// intruder has exactly one CelestialBody. The emitter holds the
// photorealistic picture texture and the brightness (luminosity).
#ifndef LUMINOUS_EMITTER_H
#define LUMINOUS_EMITTER_H

#include "CelestialBody.h"
#include <glad/glad.h>

class LuminousEmitter : virtual public CelestialBody
{
protected:
    GLuint pictureTexture; // photorealistic picture (OpenGL texture)
    float luminosity;      // brightness multiplier, 1.0 = normal

public:
    LuminousEmitter();
    LuminousEmitter(GLuint texture, float startLuminosity);

    GLuint GetPictureTexture() const { return pictureTexture; }
    float GetLuminosity() const { return luminosity; }
    void SetPictureTexture(GLuint tex) { pictureTexture = tex; }
    void SetLuminosity(float l) { luminosity = l; }

    // Light does not move on its own: the emitter just keeps its
    // energy up to date. The intruder moves itself.
    void updatePhysics(float dt, float gravityStrength);

    // The emitter's glow: a soft bright point at the centre.
    void render(float zoom, Vec2 pan);

    // Draw the photorealistic picture, centred on the body.
    void renderSprite(float zoom, Vec2 pan);

    const char* getBodyType() const { return "LuminousEmitter"; }
};

#endif
