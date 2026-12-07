#version 430 core
// blur.fs — 9-tap Gaussian blur. uDir is (1,0) for a horizontal pass
// and (0,1) for a vertical pass. Two passes (one each way) make a
// soft round blur. The weights are the standard Gaussian weights.
// The offsets are TIGHT (1.0 and 2.2 texels, down from 1.38/3.23):
// the bloom is a gentle glow hugging the bright cores, not a wide
// fog that softens the whole galaxy.
in vec2 TexCoord;
uniform sampler2D uTex;
uniform vec2 uDir;
out vec4 fragColor;
void main()
{
    vec2 texel = 1.0 / textureSize(uTex, 0);
    vec3 c = texture(uTex, TexCoord).rgb * 0.2270270270;
    vec2 off1 = uDir * texel * 1.0;
    vec2 off2 = uDir * texel * 2.2;
    c += texture(uTex, TexCoord + off1).rgb * 0.3162162162;
    c += texture(uTex, TexCoord - off1).rgb * 0.3162162162;
    c += texture(uTex, TexCoord + off2).rgb * 0.0702702703;
    c += texture(uTex, TexCoord - off2).rgb * 0.0702702703;
    fragColor = vec4(c, 1.0);
}
