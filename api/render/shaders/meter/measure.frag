#version 450
#extension GL_GOOGLE_include_directive : require

/**
 * One pass of the exposure meter: a square of texels, METER_SIDE to a side, made into one. The
 * passes run until one texel is left, which holds the average for the whole scene.
 *
 * A stage built with SCENE reads the scene, and takes the logarithm of each pixel's brightness.
 * Any other reads what the pass before it wrote. A texel holds a sum in red and the share of it
 * that lies inside the scene in green, both scaled alike. Red over green is therefore the exact
 * average for a scene of any size.
 **/

#include "../../realtime/renderer/internal/MeterLayout.h"

layout(set = 1, binding = 0) uniform sampler2D source;

layout(location = 0) in vec2 uv;
layout(location = 0) out vec2 total;

#ifdef SCENE
// how much each channel of linear Rec. 709 light adds to its brightness
const vec3 LUMINANCE = vec3(0.2126, 0.7152, 0.0722);

// black has no logarithm, so darker light counts as this, a 1024th of white
const float DARKEST = 1.0 / 1024.0;

// the largest half float, which light with no limit counts as
const float BRIGHTEST = 65504.0;

vec2 measured(ivec2 at) {
    vec3 light = texelFetch(source, at, 0).rgb;
    // a channel that is not a number counts as black, as the grade shows it
    light = mix(light, vec3(0.0), isnan(light));
    light = clamp(light, 0.0, BRIGHTEST);
    return vec2(log2(max(dot(light, LUMINANCE), DARKEST)), 1.0);
}
#else
vec2 measured(ivec2 at) {
    return texelFetch(source, at, 0).rg;
}
#endif

void main() {
    ivec2 first = ivec2(gl_FragCoord.xy) * METER_SIDE;
    // the last square of a row or a column can reach past the edge
    ivec2 end = min(first + METER_SIDE, textureSize(source, 0));
    total = vec2(0.0);
    for (int y = first.y; y < end.y; y++) {
        for (int x = first.x; x < end.x; x++) {
            total += measured(ivec2(x, y));
        }
    }
    total /= float(METER_SIDE * METER_SIDE);
}
