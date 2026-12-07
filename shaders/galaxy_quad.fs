#version 430 core
// galaxy_quad.fs — photographic galaxy picture fragment shader
// (4.30). LAYER 1 (base, detail): the photorealistic spiral picture.
// It is multiplied by 0.55, never drawn at full white.
// BLACK-BACKDROP FIX: the sprite textures have a dark blue
// background that is NOT pure black. Under additive blending that
// dark blue adds a visible haze around the galaxy, so the sky is
// dark blue/purple instead of pure black. Two fixes:
// (a) THRESHOLD: pixels darker than ~0.06 (linear) are faded to
// black, so only the galaxy itself contributes light; the sky
// stays pure #05070C black. The smoothstep keeps the faint outer
// arms (they are brighter than the background) while killing the
// flat dark-blue texture background.
// (b) RADIAL FADE: the quad fades to transparent at its edges, so
// no square edge or halo ring of haze is visible around a galaxy.
// The fade only touches the outer 15% (r > 0.85), the galaxy's
// main body is untouched.
in vec2 TexCoord;
uniform sampler2D uTex;
uniform float uAlpha;
out vec4 fragColor;
void main()
{
    vec3 c = texture(uTex, TexCoord).rgb;
    // (a) kill the dark-blue texture background. Threshold lowered
    // to 0.010-0.040 (was 0.015-0.060): the merger's remnant must
    // stay FILLED with faint photographic detail, and the old
    // threshold killed the picture's faint outer arms, leaving
    // black voids where the discs were. The flat texture
    // background is ~0.006 linear, so it is still killed; the
    // faint arms (~0.03-0.055) now survive.
    float peak = max(c.r, max(c.g, c.b));
    float keep = smoothstep(0.010, 0.040, peak);
    // (b) radial fade to transparent at the quad edges
    vec2 d = TexCoord - 0.5;
    float r = length(d) * 2.0;
    float fade = 1.0 - smoothstep(0.85, 1.05, r);
    fragColor = vec4(c * 0.55 * uAlpha * keep * fade, 1.0);
}
