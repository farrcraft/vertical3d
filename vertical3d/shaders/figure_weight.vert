#version 450

/**
 * The vertex half of the weights drawn over a figure's meshes. The points are on the figure's
 * plane, and the push constant places the plane in the world.
 **/

layout(location = 0) in vec2 position;
layout(location = 1) in float weight;

layout(location = 0) out float fragmentWeight;

// set 0, the camera the whole pass draws through, updated once per frame
layout(set = 0, binding = 0) uniform Camera {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 viewport;
} camera;

layout(push_constant) uniform Push {
    mat4 place;
} push;

void main() {
    gl_Position = camera.viewProjection * push.place * vec4(position, 0.0, 1.0);
    fragmentWeight = weight;
}
