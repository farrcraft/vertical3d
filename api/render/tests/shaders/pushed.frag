#version 450

/**
 * A full-screen pass that writes the colour it is pushed, so a picture of it says which push
 * constants reached the draw. Set 1 is declared by the pipeline and read by nothing here.
 **/

layout(push_constant) uniform Push {
    vec4 colour;
} push;

layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 colour;

void main() {
    colour = push.colour;
}
