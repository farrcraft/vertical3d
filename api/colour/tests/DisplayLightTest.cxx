/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/colour/Transform.h>
#include <api/colour/tools/displaylight/Shader.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <system_error>

#include <boost/test/unit_test.hpp>

#include <glm/common.hpp>
#include <glm/vec3.hpp>

namespace {

namespace colour = v3d::colour;
namespace displaylight = v3d::colour::tools::displaylight;

/** What an sRGB screen is sent for one channel of linear light. **/
float encoded(float light) {
    const float held = std::clamp(light, 0.0F, 1.0F);
    return held <= 0.0031308F ? held * 12.92F : (1.055F * std::pow(held, 1.0F / 2.4F)) - 0.055F;
}

/** Whether two numbers agree to about five digits, as two compilers' roundings of one do. **/
bool close(double left, double right) {
    return std::abs(left - right) <= (1.0e-5 * std::max(std::abs(left), std::abs(right))) + 1.0e-9;
}

/**
 * Where two shaders first differ, or npos when they are the same but for the rounding of their
 * numbers.
 **/
std::size_t difference(const std::string & left, const std::string & right) {
    const char * at = left.data();
    const char * other = right.data();
    const char * end = at + left.size();
    const char * otherEnd = other + right.size();
    while (at != end && other != otherEnd) {
        double number = 0.0;
        double otherNumber = 0.0;
        // a sign is compared as text
        const std::from_chars_result read = *at == '-' ? std::from_chars_result { at, std::errc::invalid_argument } : std::from_chars(at, end, number);
        if (read.ec == std::errc()) {
            const std::from_chars_result otherRead = std::from_chars(other, otherEnd, otherNumber);
            if (otherRead.ec != std::errc() || !close(number, otherNumber)) {
                return static_cast<std::size_t>(at - left.data());
            }
            at = read.ptr;
            other = otherRead.ptr;
        } else if (*at++ != *other++) {
            return static_cast<std::size_t>(at - left.data() - 1);
        }
    }
    return at == end && other == otherEnd ? std::string::npos : static_cast<std::size_t>(at - left.data());
}

BOOST_AUTO_TEST_CASE(the_committed_tone_shader_is_what_the_tool_writes_test) {
    std::ifstream file(V3D_TONE_SHADER, std::ios::binary);
    const std::string committed { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
    BOOST_TEST_REQUIRE(!committed.empty());
    const std::string written = displaylight::shader();
    const std::size_t at = difference(committed, written);
    BOOST_TEST(at == std::string::npos, "the committed shader differs at \"" << committed.substr(std::min(at, committed.size()), 60)
        << "\". Run colour_displaylight to write it again");
}

// moya writes a picture through ACEScg and the default view. The light the tool stops at, held to
// what a screen shows and encoded, has to be that picture
BOOST_AUTO_TEST_CASE(the_display_light_encoded_is_moyas_picture_test) {
    const colour::Config config;
    const colour::Transform light = displaylight::transform();
    const colour::Transform acescg = config.input("lin_rec709_scene").value();
    const std::string screen = config.defaultDisplay();
    const colour::Transform display = config.display(screen, config.defaultView(screen)).value();
    const glm::vec3 colours[] = { glm::vec3(0.0F), glm::vec3(0.18F), glm::vec3(1.0F), glm::vec3(128.0F), { 1.0F, 0.0F, 0.0F }, { 0.0F, 6.0F, 0.0F },
        { 0.0F, 0.0F, 1.856F }, { 0.05F, 0.4F, 0.9F }, { 40.0F, 25.0F, 0.3F } };
    for (const glm::vec3 & rgb : colours) {
        const glm::vec3 shown = glm::clamp(display.apply(acescg.apply(rgb)), 0.0F, 1.0F);
        const glm::vec3 given = light.apply(rgb);
        BOOST_TEST_CONTEXT(rgb.r << ", " << rgb.g << ", " << rgb.b) {
            for (int i = 0; i < 3; ++i) {
                BOOST_TEST(std::abs(encoded(given[i]) - shown[i]) <= 0.0005F, encoded(given[i]) << " is not " << shown[i]);
            }
        }
    }
}

};  // namespace
