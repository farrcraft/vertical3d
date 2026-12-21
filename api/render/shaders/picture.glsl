/**
 * How the canvases read a picture's texture. They blend premultiplied, so every texel is used
 * with its colour multiplied by its alpha.
 *
 * A texture packed for the canvases is premultiplied when it is stored, so filtering mixes
 * texels as they are drawn and a part's edge does not darken. Any other texture is straight,
 * and is multiplied here, after filtering.
 **/

/**
 * @param texel what was sampled
 * @param straight not 0 when the texture is stored straight
 * @return the texel premultiplied
 **/
vec4 premultiplied(vec4 texel, uint straight) {
    return straight != 0u ? vec4(texel.rgb * texel.a, texel.a) : texel;
}

/**
 * @return a straight colour premultiplied, as the canvases' blend takes it
 **/
vec4 premultiply(vec4 straight) {
    return vec4(straight.rgb * straight.a, straight.a);
}
