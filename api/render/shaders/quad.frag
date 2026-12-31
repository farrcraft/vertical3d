#version 450
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require

/**
 * The fragment stage of the batched quad primitive.
 *
 * Every texture is read from the one array at set 1, at the slot the batch pushes. An
 * untextured quad reads the 1x1 white texture's slot rather than going through a second
 * pipeline. A single channel texture, such as a glyph atlas, is given a view that swizzles its
 * one channel into alpha, so the value is in alpha whatever the slot holds.
 *
 * The branches are how a batch is drawn, uniform across a draw. A distance field holds signed
 * distances rather than coverage, and a distance has to be thresholded to become an alpha. The
 * quad's glyph field says where: at the glyph's edge, or where an effect drawn from the field
 * reaches. A curve glyph is drawn from its quadratic curves, which say how much of each pixel
 * it covers at any size and under any transform. Everything else multiplies its texel into
 * its colour, but for a coverage glyph, whose texel's alpha is its coverage.
 *
 * Text's coverage is corrected by text.glsl, so it looks the same weight in a target of display
 * values and in one of linear light. A quad whose contrast is below 0 is not text.
 *
 * Everything is written premultiplied, as the pipeline blends. A picture's texel
 * is premultiplied by picture.glsl when its texture is stored straight, and its
 * colour is applied premultiplied.
 *
 * A quad's colour is display-referred: the value written is the value that should appear. A
 * target that holds linear light would show that value too bright. Built with LINEARISE, the
 * stage decodes the colour to linear before writing it. An _SRGB target's encoding then gives
 * the authored value back, and a floating-point target holds the light the value stands for.
 **/

layout(location = 0) in vec2 fragmentUv;
layout(location = 1) in vec4 fragmentColour;
layout(location = 2) flat in uint fragmentGlyph;
layout(location = 3) flat in float fragmentContrast;

layout(location = 0) out vec4 outColour;

// set 1 is every texture the context holds, and the batch's is the one at its slot
layout(set = 1, binding = 0) uniform sampler2D textures[];

layout(push_constant) uniform Push {
    mat4 projection;
    uint text;
    uint texture;
    uint bands;
    uint straight;  // not 0 when the batch's texture is stored straight
} push;

#include "../realtime/renderer/internal/TextModes.h"

#include "curves.glsl"
#include "field.glsl"

#ifdef LINEARISE
// the decode, which an _SRGB target's encode on store undoes
#include "srgb.glsl"
#define LINEAR_TARGET
#endif

#include "text.glsl"
#include "colour.glsl"
#include "picture.glsl"

void main() {
    // the em square's size in pixels, taken here, where every sample of a quad reaches it
    vec2 pixelsPerEm = 1.0 / max(fwidth(fragmentUv), vec2(1.0 / 65536.0));
    // what is written, straight until the end
    vec4 straight;
    if (push.text == CURVES && (fragmentGlyph & COLOUR_PROGRAM) != 0u) {
        // a colour glyph in its own colours, the text's colour for a layer that takes it, faded
        // by the text's alpha
        vec4 painted = colourGlyph(push.texture, push.bands, fragmentUv, fragmentGlyph & ~COLOUR_PROGRAM, vec4(fragmentColour.rgb, 1.0), pixelsPerEm);
        straight = painted.a > 0.0 ? vec4(painted.rgb / painted.a, painted.a * fragmentColour.a) : vec4(0.0);
    } else if (push.text == CURVES) {
        // uv is the sample's place in the glyph, in em units
        float coverage = textCoverage(curveCoverage(push.texture, push.bands, fragmentUv, fragmentGlyph), fragmentColour.rgb, fragmentContrast);
        straight = vec4(fragmentColour.rgb, fragmentColour.a * coverage);
    } else {
        vec4 texel = texture(textures[push.texture], fragmentUv);
        if (push.text == DISTANCE) {
            // a glyph's own edge, or an effect drawn from its field, by the quad's ramp
            float coverage = textCoverage(fieldCoverage(texel.a, fragmentGlyph), fragmentColour.rgb, fragmentContrast);
            straight = vec4(fragmentColour.rgb, fragmentColour.a * coverage);
        } else if (fragmentContrast >= 0.0) {
            // a coverage glyph, its coverage in alpha
            straight = vec4(fragmentColour.rgb, fragmentColour.a * textCoverage(texel.a, fragmentColour.rgb, fragmentContrast));
        } else {
            vec4 picture = premultiply(fragmentColour) * premultiplied(texel, push.straight);
#ifndef LINEARISE
            outColour = picture;
            return;
#else
            // decoded straight, since the decode is of a colour and not of a colour times its alpha
            straight = picture.a > 0.0 ? vec4(picture.rgb / picture.a, picture.a) : vec4(0.0);
#endif
        }
    }
#ifdef LINEARISE
    straight.rgb = linear(straight.rgb);
#endif
    outColour = premultiply(straight);
}
