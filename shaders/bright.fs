#version 430 core
// bright.fs — brightness threshold pass. Keeps only pixels whose
// luminance is above 1.2 (the bright cores and the brightest star
// clusters) and outputs black for the rest. Only the brightest parts
// get blurred into bloom, so the dark sky stays dark and the bloom
// is a gentle glow around the cores, not a fog over the whole image.
// (Raised from 0.85: at 0.85 the arms passed the threshold and the
// bloom blurred the whole galaxy soft.)
in vec2 TexCoord;
uniform sampler2D uTex;
out vec4 fragColor;
void main()
{
    vec3 c = texture(uTex, TexCoord).rgb;
    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
    if (lum > 1.2)
        fragColor = vec4(c, 1.0);
    else
        fragColor = vec4(0.0, 0.0, 0.0, 1.0);
}
