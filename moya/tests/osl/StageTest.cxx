/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <Imath/ImathBox.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfInputFile.h>
#include <OpenEXR/ImfPixelType.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

#include "../Runs.h"

namespace {

using v3d::moya::tracing::runs::moya;
using v3d::moya::tracing::runs::Run;

/** The colour channels of a picture moya writes. **/
constexpr std::array<const char *, 3> kChannels { "R", "G", "B" };

/** A picture's red, green and blue, three floats a pixel, by rows from the top. **/
struct Picture {
    std::size_t width { 0 };
    std::size_t height { 0 };
    std::vector<float> values;

    /** One channel of the pixel at a column and a row. **/
    float at(std::size_t x, std::size_t y, std::size_t channel) const {
        return values[(((y * width) + x) * kChannels.size()) + channel];
    }
};

/**
 * The picture moya.exe renders of a scene in data/, run from the suite's directory, as the EXR it
 * writes reads back.
 **/
Picture rendered(const std::string & scene) {
    const boost::filesystem::path file = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_osl_stage_%%%%%%%%.exr");
    const Run run = moya("--file data/" + scene + " --output \"" + file.string() + "\"");
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    Picture out;
    {
        Imf::InputFile input(file.string().c_str());
        const Imath::Box2i & window = input.header().dataWindow();
        // moya writes a picture with no crop from the image's top left
        BOOST_TEST_REQUIRE((window.min.x == 0 && window.min.y == 0));
        out.width = static_cast<std::size_t>(window.max.x) + 1U;
        out.height = static_cast<std::size_t>(window.max.y) + 1U;
        out.values.resize(out.width * out.height * kChannels.size());
        char * const values = reinterpret_cast<char *>(out.values.data());
        const std::size_t pixel = sizeof(float) * kChannels.size();
        Imf::FrameBuffer frame;
        for (std::size_t channel = 0; channel < kChannels.size(); ++channel) {
            frame.insert(kChannels.at(channel), Imf::Slice(Imf::FLOAT, values + (channel * sizeof(float)), pixel, pixel * out.width));
        }
        input.setFrameBuffer(frame);
        input.readPixels(0, window.max.y);
    }
    boost::system::error_code ignored;
    boost::filesystem::remove(file, ignored);
    return out;
}

// a stage whose materials name OSL shaders by their files renders through moya.exe as its RIB file
// does: a pattern of bands that feeds OpenPBR's base colour, and a surface written in OSL
BOOST_AUTO_TEST_CASE(moya_osl_a_stage_renders_as_its_rib_file_test) {
    const Picture usd = rendered("materials-osl.usda");
    const Picture rib = rendered("materials-osl.rib");
    BOOST_TEST_REQUIRE(usd.values.size() == rib.values.size());
    BOOST_TEST_REQUIRE(usd.width == rib.width);
    // the two draw the same samples, so the pictures differ only where the camera's mirror rounds
    float apart = 0.0F;
    for (std::size_t i = 0; i < usd.values.size(); ++i) {
        apart = std::fmax(apart, std::fabs(usd.values[i] - rib.values[i]));
    }
    BOOST_TEST(apart < 1.0e-4F);

    // the left sphere takes its pattern's blue tint and the right its surface's green base, which
    // neither would take if its OSL shader were left out
    bool tinted = false;
    bool glazed = false;
    for (std::size_t y = 0; y < usd.height; ++y) {
        for (std::size_t x = 0; x < usd.width; ++x) {
            const float red = usd.at(x, y, 0);
            const bool lit = red > 0.01F;
            if (x < usd.width / 2U) {
                tinted = tinted || (lit && usd.at(x, y, 2) > 1.5F * red);
            } else {
                glazed = glazed || (lit && usd.at(x, y, 1) > 1.5F * red);
            }
        }
    }
    BOOST_TEST(tinted);
    BOOST_TEST(glazed);
}

};  // namespace
