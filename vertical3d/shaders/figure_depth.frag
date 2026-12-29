#version 450
#extension GL_EXT_nonuniform_qualifier : require

/**
 * The fragment half of the depth of a figure's parts. It leaves a depth where a part hides at least
 * half of what is behind it. The pipeline's blend keeps the colour that is there.
 **/

layout(location = 0) in vec2 fragmentUv;
layout(location = 1) in float fragmentAlpha;

layout(location = 0) out vec4 colour;

// set 1 is every texture the context holds, and the batch's is the one at its slot
layout(set = 1, binding = 0) uniform sampler2D textures[];

layout(push_constant) uniform Push {
    uint texture;
} push;

void main() {
    // the farthest depth is never less than what is there, so it leaves that. The device is not
    // asked for the feature a discard needs
    bool hides = texture(textures[push.texture], fragmentUv).a * fragmentAlpha >= 0.5;
    gl_FragDepth = hides ? gl_FragCoord.z : 1.0;
    colour = vec4(0.0);
}
