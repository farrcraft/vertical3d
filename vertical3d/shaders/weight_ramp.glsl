/**
 * The colours the editor shows a weight in, for each shader that draws one.
 *
 * A shader finds the colour at each pixel and not at the vertices, because a blend of two of the
 * ramp's colours is not the colour of the weight between.
 **/

// the colour of a weight from 0 to 1: blue, cyan, green, yellow and red, at equal steps
vec3 ramp(float weight) {
    const vec3 stops[5] = vec3[5](vec3(0.10, 0.15, 0.85), vec3(0.05, 0.75, 0.85), vec3(0.10, 0.80, 0.15), vec3(0.95, 0.85, 0.10), vec3(0.90, 0.10, 0.08));
    float along = clamp(weight, 0.0, 1.0) * 4.0;
    int stop = min(int(along), 3);
    return mix(stops[stop], stops[stop + 1], along - float(stop));
}
