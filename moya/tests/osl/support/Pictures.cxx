/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/osl/support/Pictures.h>

#include <moya/tests/support/Runs.h>

#include <Imath/ImathBox.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfInputFile.h>
#include <OpenEXR/ImfPixelType.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::moya::tracing::osl {

Picture rendered(const std::string & file, const std::string & arguments) {
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_osl_%%%%%%%%.exr");
    // moya.exe logs to the file of the suite's directory, after what earlier runs logged
    const boost::filesystem::path log("v3d.log");
    boost::system::error_code ignored;
    const std::uintmax_t before = boost::filesystem::exists(log) ? boost::filesystem::file_size(log, ignored) : 0;
    const runs::Run run = runs::moya("--file \"" + file + "\" --output \"" + written.string() + "\" " + arguments);
    BOOST_TEST_REQUIRE(run.succeeded, run.printed);
    Picture out;
    {
        std::ifstream stream(log.string(), std::ios::binary);
        stream.seekg(static_cast<std::streamoff>(before));
        out.logged.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    }
    {
        Imf::InputFile input(written.string().c_str());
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
    boost::filesystem::remove(written, ignored);
    return out;
}

float apart(const Picture & one, const Picture & other, std::size_t first, std::size_t last) {
    if (one.values.size() != other.values.size() || one.width != other.width || one.values.empty()) {
        return INFINITY;
    }
    float out = 0.0F;
    for (std::size_t y = 0; y < one.height; ++y) {
        for (std::size_t x = first; x < std::min(last, one.width); ++x) {
            for (std::size_t channel = 0; channel < kChannels.size(); ++channel) {
                out = std::fmax(out, std::fabs(one.at(x, y, channel) - other.at(x, y, channel)));
            }
        }
    }
    return out;
}

};  // namespace v3d::moya::tracing::osl
