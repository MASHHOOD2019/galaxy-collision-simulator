#version 430 core
// galaxy.vert — point-sprite vertex shader. Each particle is one
// GL_POINT, read straight from the SSBO by gl_VertexID (no VBO).
// The position is in world pixels; the camera turns it into screen
// pixels. gl_PointSize scales with zoom and depth, per the spec:
//   baseSize * zoom / max(depth, 0.25)
// Background stars (layer 3) are already in screen pixels, so they
// skip the camera transform and the zoom.
struct Particle
{
    vec4 posAndSize;    // xyz world position, w base point size (px)
    vec4 velAndMass;    // xyz velocity, w luminance weight
    vec4 colorAndLayer; // rgb linear HDR color, w layer
};

layout(std430, binding = 0) buffer Particles
{
    Particle particles[];
};

uniform vec2 uRes;     // window size in pixels
uniform vec2 uCenter;  // world centre (960, 540): the camera zooms about it
uniform float uZoom;   // camera zoom (1.0 = normal)
uniform vec2 uPan;     // camera pan in SCREEN pixels (mouse drag)
uniform vec2 uViewOrigin; // top-left of the centre viewport, window pixels
uniform vec2 uViewCenter; // centre of the viewport, viewport pixels
uniform float uViewScale; // world -> screen scale (viewport fit)

out vec3 vColor;
out float vLayer;

void main()
{
    Particle pt = particles[gl_VertexID];
    float layer = pt.colorAndLayer.w;
    vec2 screenPos;
    float size;
    if (layer > 2.5)
    {
        // Background star: already in viewport pixels, fixed on the sky.
        screenPos = uViewOrigin + pt.posAndSize.xy;
        size = pt.posAndSize.w;
    }
    else
    {
        // Galaxy particle: world -> viewport about the world centre,
        // scaled to fit the viewport, then zoom, then pan.
        screenPos = uViewOrigin + uViewCenter
            + (pt.posAndSize.xy - uCenter) * uViewScale * uZoom + uPan;
        // Depth clamps at 0.5 (max 2x size boost). At 0.25 a particle
        // with z=-4 became 4x its size (16x the area), so the dense
        // bulge blew out to a white square at the centre. The bulge
        // is flat (z=0) so it renders at its true 3-5 px size.
        float depth = max(pt.posAndSize.z + 1.0, 0.5);
        size = pt.posAndSize.w * uViewScale * uZoom / depth;
    }
    gl_PointSize = size;
    // The luminance weight scales the colour: bright clusters shine,
    // faint gas barely glows.
    vColor = pt.colorAndLayer.rgb * pt.velAndMass.w;
    vLayer = layer;
    vec2 ndc;
    ndc.x = (screenPos.x / uRes.x) * 2.0 - 1.0;
    ndc.y = 1.0 - (screenPos.y / uRes.y) * 2.0;
    gl_Position = vec4(ndc, 0.0, 1.0);
}
