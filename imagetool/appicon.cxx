/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

/**
 * appicon draws an app's SVG icon at each size an icon file holds, and writes the .ico the
 * build embeds in the app's executable.
 *
 *     appicon <icon.svg> <icon.ico>
 *
 * It is a step of the build rather than an app, so it has no icon of its own.
 **/

#include <api/asset/File.h>
#include <api/asset/Writer.h>
#include <api/image/Icon.h>
#include <api/image/Writer.h>
#include <api/type/Failure.h>

#include <cstdio>
#include <cstdlib>
#include <expected>
#include <optional>
#include <string>

#include <boost/filesystem/path.hpp>

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::fputs("usage: appicon <icon.svg> <icon.ico>\n", stderr);
        return EXIT_FAILURE;
    }
    const std::optional<std::string> svg = v3d::asset::readFile(argv[1]);
    if (!svg) {
        std::fprintf(stderr, "error: %s could not be read\n", argv[1]);
        return EXIT_FAILURE;
    }
    const auto drawn = v3d::image::drawIcon(*svg);
    if (!drawn) {
        std::fprintf(stderr, "error: %s cannot be drawn: %s\n", argv[1], drawn.error().reason.c_str());
        return EXIT_FAILURE;
    }
    const v3d::image::Encoded icon = v3d::image::encodeIcon(*drawn);
    if (!icon) {
        std::fprintf(stderr, "error: %s cannot be encoded: %s\n", argv[2], icon.error().reason.c_str());
        return EXIT_FAILURE;
    }
    if (const std::expected<void, v3d::type::Failure> written = v3d::asset::writeFile(boost::filesystem::path(argv[2]), *icon); !written) {
        std::fprintf(stderr, "error: %s\n", written.error().reason.c_str());
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
