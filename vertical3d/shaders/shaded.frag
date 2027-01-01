#version 450
#extension GL_GOOGLE_include_directive : require

/**
 * The fragment half of the editor's shaded pass.
 *
 * The light is at the eye, so a surface facing the view is brightest, and one seen edge on is
 * darkest. Either side of a surface is lit alike, so a back face a view shows is not black.
 *
 * A surface whose alpha is zero is drawn by the weight in its red.
 **/

layout(location = 0) in vec3 viewNormal;
layout(location = 1) in vec4 surface;

layout(location = 0) out vec4 colour;

// how much of the colour a surface seen edge on keeps
const float ambient = 0.3;

#include "weight_ramp.glsl"

void main() {
    float facing = abs(normalize(viewNormal).z);
    vec3 base = surface.a > 0.5 ? surface.rgb : ramp(surface.r);
    colour = vec4(base * (ambient + ((1.0 - ambient) * facing)), 1.0);
}
