#version 450

/**
 * The vertex stage of the world space quad primitive.
 *
 * The same quad as quad.vert's with a world position rather than a pixel one. The camera at
 * set 0 is the only transform, as it is for a line.
 *
 * Built with DARK, it reads a picture's dark colour in place of a glyph's data, for the
 * two-colour pipelines.
 **/

layout(location = 0) in vec3 position;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec4 colour;
#ifdef DARK
layout(location = 3) in vec3 dark;
#else
layout(location = 3) in uint glyph;
layout(location = 4) in float contrast;
#endif

layout(location = 0) out vec2 fragmentUv;
layout(location = 1) out vec4 fragmentColour;
#ifdef DARK
// the colour where the texture is black, already times the picture's alpha
layout(location = 2) out vec3 fragmentDark;
#else
// where a curve glyph's bands start, or a distance field's ramp, the same at every corner
layout(location = 2) flat out uint fragmentGlyph;
// how much text's coverage is strengthened, or below 0 for what is not text
layout(location = 3) flat out float fragmentContrast;
#endif

// set 0 holds per frame data: the camera the whole pass draws through
layout(set = 0, binding = 0) uniform Camera {
    mat4 view;
    mat4 projection;
    mat4 viewProjection;
    vec4 viewport;
} camera;

// per submission data: a colour every quad of the canvas is multiplied by, white for none. For a
// batch of pictures it is premultiplied, as their colours are
layout(push_constant) uniform Push {
    vec4 tint;
} push;

void main() {
    gl_Position = camera.viewProjection * vec4(position, 1.0);
    fragmentUv = uv;
    fragmentColour = colour * push.tint;
#ifdef DARK
    fragmentDark = dark * push.tint.rgb;
#else
    fragmentGlyph = glyph;
    fragmentContrast = contrast;
#endif
}
