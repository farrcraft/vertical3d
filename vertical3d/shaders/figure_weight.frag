#version 450
#extension GL_GOOGLE_include_directive : require

/**
 * The fragment half of the weights drawn over a figure's meshes. The image shows through them, and
 * they are not lit, since the image is not.
 **/

layout(location = 0) in float fragmentWeight;

layout(location = 0) out vec4 colour;

// how much of what is drawn is the weight's colour. The image is the rest
const float cover = 0.5;

#include "weight_ramp.glsl"

void main() {
    colour = vec4(ramp(fragmentWeight), cover);
}
