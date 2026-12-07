#version 430 core
// galaxy_quad.vs — pixel-space quad vertex shader (4.30). Positions
// come in window pixels and are converted to NDC here. Used for the
// galaxy picture quad (Layer 1, photographic detail), whose four
// corners are computed on the CPU (centre + rotation + size).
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
