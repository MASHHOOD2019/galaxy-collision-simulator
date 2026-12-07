#version 330 core
// Solid colour. Used for the trail fade: a black quad with a small
// alpha is drawn over the trail framebuffer, so the old stars fade
// by a fixed fraction each frame instead of vanishing at once.
uniform vec4 uColor;
out vec4 fragColor;
void main()
{
    fragColor = uColor;
}
