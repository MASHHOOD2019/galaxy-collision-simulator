#version 330 core
// Text vertex shader. Positions are in window pixels (the glyph quad
// corners are computed on the CPU), converted to NDC here. Same shape
// as the picture-quad shader, so the text sits exactly where asked.
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec2 aTex;
uniform vec2 uRes;
out vec2 TexCoord;
void main()
{
    TexCoord = aTex;
    vec2 ndc;
    ndc.x = (aPos.x / uRes.x) * 2.0 - 1.0;
    ndc.y = 1.0 - (aPos.y / uRes.y) * 2.0;
    gl_Position = vec4(ndc, 0.0, 1.0);
}
