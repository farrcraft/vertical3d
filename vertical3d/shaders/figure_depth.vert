#version 450

/**
 * The vertex half of the depth of a figure's parts, whose points are in the world.
 **/

layout(location = 0) in vec3 position;
layout(location = 1) in vec2 uv;
layout(location = 2) in float alpha;

layout(location = 0) out vec2 fragmentUv;
layout(location = 1) out float fragmentAlpha;

// set 0, the camera the whole pass draws through, updated once per frame
layout(set = 0, binding = 0) uniform Camera {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 viewport;
} camera;

void main() {
    gl_Position = camera.viewProjection * vec4(position, 1.0);
    fragmentUv = uv;
    fragmentAlpha = alpha;
}
