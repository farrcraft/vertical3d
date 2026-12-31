#version 450
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require

/**
 * The fragment stage of the world space quad primitive.
 *
 * quad.frag in the world. Every texture is read from the one array at set 1, at the slot the
 * batch pushes, and an untextured quad reads the 1x1 white texture's slot rather than going
 * through a second pipeline. A batch of curve glyphs finds each pixel's coverage from the
 * curves that cross it, so text in the world is sharp at any distance and angle. A batch of
 * distance fields draws the effects beneath it, each where the quad's ramp says. The branch is
 * uniform across a draw.
 *
 * Everything is written premultiplied. A picture's colour arrives premultiplied, with an
 * additive picture's alpha 0, so the one blend adds it rather than laying it over. Text's colour
 * arrives straight and is premultiplied once its coverage is known.
 *
 * Text's coverage is corrected by text.glsl, as quad.frag's is. Built with LINEAR_TARGET, for a
 * target that holds linear light, a quad's colour is in linear light. FLOAT_TARGET is added for
 * a floating-point one, which keeps light above white.
 *
 * Built with DARK, the stage draws only pictures, with a two-colour tint: the texture's colour
 * moves from the dark colour where it is black to the light colour where it is white.
 *
 * Built with SCREEN, it draws what is blended by screen into a floating-point target. Screen
 * scales what is there by one minus the picture's colour, and a target that clamps nothing would
 * take light away for a colour above white. With DUAL_SOURCE too, the stage writes the colour
 * held between 0 and 1 as a second output for the blend to scale by. Without it, for a device
 * with no such blend, the picture itself is held at white.
 **/

layout(location = 0) in vec2 fragmentUv;
layout(location = 1) in vec4 fragmentColour;
#ifdef DARK
layout(location = 2) in vec3 fragmentDark;
#else
layout(location = 2) flat in uint fragmentGlyph;
layout(location = 3) flat in float fragmentContrast;
#endif

#if defined(SCREEN) && defined(DUAL_SOURCE)
layout(location = 0, index = 0) out vec4 outColour;
// what the blend takes from one to scale what is there
layout(location = 0, index = 1) out vec4 outScreen;
#else
layout(location = 0) out vec4 outColour;
#endif

// set 1 is every texture the context holds, and the batch's is the one at its slot
layout(set = 1, binding = 0) uniform sampler2D textures[];

layout(push_constant) uniform Push {
    vec4 tint;
    uint texture;
    uint bands;
    uint mode;
    uint straight;  // not 0 when the batch's texture is stored straight
} push;

#include "picture.glsl"

// write a premultiplied colour as the pipeline's blend takes it
void writeColour(vec4 colour) {
#if defined(SCREEN) && defined(DUAL_SOURCE)
    outColour = colour;
    outScreen = clamp(colour, 0.0, 1.0);
#elif defined(SCREEN)
    outColour = min(colour, vec4(1.0));
#else
    outColour = colour;
#endif
}

#ifdef DARK

void main() {
    vec4 texel = premultiplied(texture(textures[push.texture], fragmentUv), push.straight);
    // texel.a - texel.rgb is how dark the texel is, premultiplied
    vec3 mixed = ((texel.a - texel.rgb) * fragmentDark) + (texel.rgb * fragmentColour.rgb);
    writeColour(vec4(mixed, texel.a * fragmentColour.a));
}

#else

#include "../realtime/renderer/internal/TextModes.h"

#include "curves.glsl"
#include "field.glsl"

#ifdef LINEAR_TARGET
// in such a target a colour is in linear light, and its displayed value is its encoding
#include "srgb.glsl"
#endif

#include "text.glsl"

// the colour as it is displayed, for text's correction
vec3 shown(vec3 colour) {
#ifdef LINEAR_TARGET
    return display(colour);
#else
    return colour;
#endif
}

#include "colour.glsl"

void main() {
    // the em square's size in pixels, taken here, where every sample of a quad reaches it
    vec2 pixelsPerEm = 1.0 / max(fwidth(fragmentUv), vec2(1.0 / 65536.0));
    if (push.mode == CURVES && (fragmentGlyph & COLOUR_PROGRAM) != 0u) {
        // a colour glyph's colours are as they are displayed, and so is the text's colour it may
        // take. A target of linear light is given them decoded
        vec4 painted = colourGlyph(push.texture, push.bands, fragmentUv, fragmentGlyph & ~COLOUR_PROGRAM, vec4(shown(fragmentColour.rgb), 1.0), pixelsPerEm);
        vec4 straight = painted.a > 0.0 ? vec4(painted.rgb / painted.a, painted.a * fragmentColour.a) : vec4(0.0);
#ifdef LINEAR_TARGET
        straight.rgb = linear(straight.rgb);
#endif
        writeColour(premultiply(straight));
        return;
    }
    if (push.mode == CURVES) {
        // uv is the sample's place in the glyph, in em units
        float coverage = textCoverage(curveCoverage(push.texture, push.bands, fragmentUv, fragmentGlyph), shown(fragmentColour.rgb), fragmentContrast);
        writeColour(premultiply(vec4(fragmentColour.rgb, fragmentColour.a * coverage)));
        return;
    }
    vec4 texel = texture(textures[push.texture], fragmentUv);
    if (push.mode == DISTANCE) {
        float coverage = textCoverage(fieldCoverage(texel.a, fragmentGlyph), shown(fragmentColour.rgb), fragmentContrast);
        writeColour(premultiply(vec4(fragmentColour.rgb, fragmentColour.a * coverage)));
        return;
    }
    writeColour(fragmentColour * premultiplied(texel, push.straight));
}

#endif
