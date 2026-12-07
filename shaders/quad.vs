#version 430 core
// quad.vs — fullscreen quad vertex shader. Positions are already in
// NDC (-1 to 1), so there is no projection. Used by the bright, blur
// and composite passes.
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec2 aTex;
out vec2 TexCoord;
void main()
{
    TexCoord = aTex;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
