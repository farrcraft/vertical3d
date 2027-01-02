/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// colour_displaylight writes the shader that fills the realtime renderer's tone table. The file,
// api/render/shaders/tone/aces.glsl, is committed, so the renderer builds without OpenColorIO. Run
// the tool again after a new OpenColorIO, or a new built-in configuration.
//
// Usage: colour_displaylight <output.glsl>

#include <api/colour/tools/displaylight/Shader.h>

#include <cstdio>
#include <exception>
#include <fstream>
#include <ios>
#include <string>

namespace {

int run(const char * path) {
    const std::string text = v3d::colour::tools::displaylight::shader();
    std::ofstream out(path, std::ios::binary);
    out << text;
    out.close();
    if (!out) {
        std::fprintf(stderr, "colour_displaylight: %s cannot be written\n", path);
        return 1;
    }
    return 0;
}

};  // namespace

int main(int argc, char ** argv) {
    if (argc != 2) {
        std::fputs("usage: colour_displaylight <output.glsl>\n", stderr);
        return 2;
    }
    // the C streams report an error without throwing one of their own
    try {
        return run(argv[1]);
    } catch (const std::exception & error) {
        std::fprintf(stderr, "colour_displaylight: %s\n", error.what());
    } catch (...) {
        std::fputs("colour_displaylight: an unknown error\n", stderr);
    }
    return 1;
}
