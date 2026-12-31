/**
 * Where the tone table's entries are. The table holds the light a screen gives off for a scene's
 * light, in linear Rec. 709. It has TONE_SIZE entries along red, green and blue. They are close
 * together in the dark and far apart in bright light, by a logarithm that starts at black.
 *
 * The stage that fills the table and every stage that reads it include this, so they agree.
 **/

// the entries along each side
const int TONE_SIZE = 128;

// the brightest light the table holds, which is 128 times white. Brighter light is read as this
const float TONE_TOP = 128.0;

// the light around which the spacing turns from even to logarithmic
const float TONE_KNEE = 0.02;

// the place of light along each side of the table, from 0 for black to 1 for TONE_TOP
vec3 shaped(vec3 light) {
    return log2(clamp(light, 0.0, TONE_TOP) / TONE_KNEE + 1.0) / log2(TONE_TOP / TONE_KNEE + 1.0);
}

// the light at a place in the table, which undoes shaped()
vec3 unshaped(vec3 place) {
    return TONE_KNEE * (exp2(place * log2(TONE_TOP / TONE_KNEE + 1.0)) - 1.0);
}
