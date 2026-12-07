// Types.h
// Small plain types shared by every class in the Galaxy Collision
// Simulator. These replace raylib's Vector2 and Color: the project now
// renders with raw OpenGL, so it defines its own tiny types instead of
// depending on a library for a pair of floats.
// Author: Mashhood Ali
#ifndef TYPES_H
#define TYPES_H

// A 2D point or velocity. Used for every position and velocity in the
// simulation (galaxy cores, star particles, camera pan).
struct Vec2
{
    float x;
    float y;
};

// A color with red, green, blue and alpha, each from 0.0 to 1.0.
// Used for star colors and for UI panels and text.
struct ColorF
{
    float r;
    float g;
    float b;
    float a;
};

// Make a color from 0-255 channel values (the way a designer thinks
// of a color, e.g. ColorRGB(56, 189, 248) is the cyan accent).
inline ColorF ColorRGB(int r, int g, int b, int a)
{
    ColorF c;
    c.r = (float)r / 255.0f;
    c.g = (float)g / 255.0f;
    c.b = (float)b / 255.0f;
    c.a = (float)a / 255.0f;
    return c;
}

// Make a color from 0.0-1.0 channel values (the way OpenGL thinks
// of a color). Alpha defaults to fully opaque.
inline ColorF ColorFloat(float r, float g, float b, float a)
{
    ColorF c;
    c.r = r;
    c.g = g;
    c.b = b;
    c.a = a;
    return c;
}

#endif
