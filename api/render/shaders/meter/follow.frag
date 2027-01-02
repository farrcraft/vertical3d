#version 450

/**
 * The exposure of a scene that is followed, in stops, as the one texel of a target. It moves from
 * the exposure of the frame before towards the one that brings the scene's average brightness to
 * middle grey.
 **/

layout(set = 1, binding = 0) uniform sampler2D measured;  // the meter's last pass
layout(set = 1, binding = 1) uniform sampler2D before;    // the exposure of the frame before

layout(push_constant) uniform Follow {
    float offset;   // stops added to what the average asks for
    float lowest;   // the limits, in stops
    float highest;
    float rising;   // the share of the way to go this frame, from 0 to 1, when the exposure rises
    float falling;  // and when it falls
} follow;

layout(location = 0) in vec2 uv;
layout(location = 0) out float exposure;

// the light a surface of middle grey gives back in white light
const float MIDDLE_GREY = 0.18;

void main() {
    vec2 total = texelFetch(measured, ivec2(0), 0).rg;
    float goal = clamp(log2(MIDDLE_GREY) - (total.r / total.g) + follow.offset, follow.lowest, follow.highest);
    float held = texelFetch(before, ivec2(0), 0).r;
    float share = goal > held ? follow.rising : follow.falling;
    // a share of 1 takes the goal itself, which adding the difference can miss by rounding
    exposure = share < 1.0 ? held + ((goal - held) * share) : goal;
}
