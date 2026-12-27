#version 450

/**
 * The fragment half of the editor's shaded pass.
 *
 * The light is at the eye, so a surface facing the view is brightest, and one seen edge on is
 * darkest. Either side of a surface is lit alike, so a back face a view shows is not black.
 *
 * A surface whose alpha is zero is drawn by the weight in its red. The colour is found here and not
 * at the vertices, because a blend of two of the ramp's colours is not the colour of the weight
 * between.
 **/

layout(location = 0) in vec3 viewNormal;
layout(location = 1) in vec4 surface;

layout(location = 0) out vec4 colour;

// how much of the colour a surface seen edge on keeps
const float ambient = 0.3;

// the colour of a weight from 0 to 1: blue, cyan, green, yellow and red, at equal steps
vec3 ramp(float weight) {
    const vec3 stops[5] = vec3[5](vec3(0.10, 0.15, 0.85), vec3(0.05, 0.75, 0.85), vec3(0.10, 0.80, 0.15), vec3(0.95, 0.85, 0.10), vec3(0.90, 0.10, 0.08));
    float along = clamp(weight, 0.0, 1.0) * 4.0;
    int stop = min(int(along), 3);
    return mix(stops[stop], stops[stop + 1], along - float(stop));
}

void main() {
    float facing = abs(normalize(viewNormal).z);
    vec3 base = surface.a > 0.5 ? surface.rgb : ramp(surface.r);
    colour = vec4(base * (ambient + ((1.0 - ambient) * facing)), 1.0);
}
