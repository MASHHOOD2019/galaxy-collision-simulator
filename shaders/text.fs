#version 330 core
// Text fragment shader. The font atlas is a greyscale bitmap (the red
// channel holds the glyph coverage, antialiased). The colour comes from
// uColor and the atlas coverage becomes the alpha, so the text is a
// crisp coloured glyph on a transparent background.
in vec2 TexCoord;
uniform sampler2D uTex;
uniform vec4 uColor;
out vec4 fragColor;
void main()
{
    float a = texture(uTex, TexCoord).r;
    fragColor = vec4(uColor.rgb, uColor.a * a);
}
