#version 430 core
// composite.fs — the cinema step. Adds the blurred bright parts back
// onto the scene (that is the bloom), then exponential filmic tone
// mapping brings the HDR values down to the screen without clipping
// bright cores to white:
//   mapped = 1.0 - exp(-hdrColor * 1.35)
// The UI is drawn after this, never tone-mapped.
in vec2 TexCoord;
uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform float uBloomStrength; // 1.0 = bloom on, 0.0 = bloom off
out vec4 fragColor;
void main()
{
    vec3 scene = texture(uScene, TexCoord).rgb;
    vec3 bloom = texture(uBloom, TexCoord).rgb;
    vec3 hdrColor = scene + bloom * 0.5 * uBloomStrength;
    vec3 mapped = vec3(1.0) - exp(-hdrColor * 1.35);
    fragColor = vec4(mapped, 1.0);
}
