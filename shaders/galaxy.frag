#version 430 core
// galaxy.frag — point-sprite fragment shader. Never a flat circle:
// the point is cut to a disc, then a pinpoint stellar core is blended
// with an exponential atmospheric halo. Gas (layer 0) is a soft wide
// falloff with no pinpoint, so it reads as translucent nebula.
// The output alpha is the intensity, and the blend is additive
// (GL_SRC_ALPHA, GL_ONE), so overlapping cyan, gold and pink
// particles sum into incandescent white-gold cores.
in vec3 vColor;
in float vLayer;
uniform float uExposure;
out vec4 fragColor;

void main()
{
    vec2 uv = gl_PointCoord * 2.0 - 1.0;
    float r2 = dot(uv, uv);
    if (r2 > 1.0) discard;
    float pinpoint = exp(-r2 * 14.0);
    float halo = exp(-r2 * 3.0) * 0.35;
    float intensity = (vLayer < 0.5) ? exp(-r2 * 2.6) : (pinpoint + halo);
    fragColor = vec4(vColor * intensity * uExposure, intensity);
}
