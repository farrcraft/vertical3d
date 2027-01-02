/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/colour/Transform.h>
#include <api/colour/tools/displaylight/Shader.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <format>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/common.hpp>
#include <glm/vec3.hpp>

namespace {

namespace colour = v3d::colour;
namespace displaylight = v3d::colour::tools::displaylight;

/**
 * How far a number may be from the committed one, as a share of its size. Two compilers' roundings
 * of one are closer together.
 **/
constexpr double kRounding = 1.0e-5;

/**
 * The same for the gamma of the gamut's upper hull, the third number of each entry of the cusp
 * table. OpenColorIO halves a range of gammas until it is below 1e-5, by asking whether five points
 * are outside the gamut. Beside the answer they are so nearly on its edge that the last bit of
 * their colour decides, and another rounding leads to a gamma many steps away. Fused multiply-adds,
 * which arm64 has and x64 is built without, move the 360 gammas by up to 1.7e-4 of their size. A
 * thousand random roundings of the last bit moved them by up to 6.6e-4.
 **/
constexpr double kHullRounding = 1.0e-3;

/**
 * How far apart two entries of the reach table may be, in its own units. OpenColorIO halves a range
 * of 50 until it is below 0.01, which is 13 times, so an entry is a multiple of this step. Another
 * rounding can turn the last answer, and moves the entry by one step.
 **/
constexpr double kReachStep = 50.0 / 8192.0;

/** A number in a shader, and the text it is written as. **/
struct Number {
    double value = 0.0;
    std::size_t begin = 0;
    std::size_t end = 0;
};

/** What an sRGB screen is sent for one channel of linear light. **/
float encoded(float light) {
    const float held = std::clamp(light, 0.0F, 1.0F);
    return held <= 0.0031308F ? held * 12.92F : (1.055F * std::pow(held, 1.0F / 2.4F)) - 0.055F;
}

/** The numbers of a shader in order. A digit in a name is not one, and a sign is left as text. **/
std::vector<Number> numbersOf(const std::string & text) {
    std::vector<Number> numbers;
    const auto named = [](char letter) { return std::isalnum(static_cast<unsigned char>(letter)) != 0 || letter == '_'; };
    for (std::size_t at = 0; at < text.size();) {
        Number number { .begin = at };
        if (std::isdigit(static_cast<unsigned char>(text[at])) != 0 && (at == 0 || !named(text[at - 1]))) {
            const std::from_chars_result read = std::from_chars(text.data() + at, text.data() + text.size(), number.value);
            number.end = static_cast<std::size_t>(read.ptr - text.data());
            numbers.push_back(number);
            at = number.end;
        } else {
            ++at;
        }
    }
    return numbers;
}

/** A shader's text without its numbers. **/
std::string wordsOf(const std::string & text, const std::vector<Number> & numbers) {
    std::string words;
    std::size_t from = 0;
    for (const Number & number : numbers) {
        words += text.substr(from, number.begin - from) + "#";
        from = number.end;
    }
    return words + text.substr(from);
}

/** Which numbers are the entries of a table, as the first and the one after the last. **/
std::pair<std::size_t, std::size_t> entriesOf(const std::string & text, const std::vector<Number> & numbers, const std::string & table) {
    const std::size_t begin = text.find("](", text.find(table + "_values["));
    const std::size_t end = text.find(';', begin);
    const auto before = [&numbers](std::size_t at) {
        return static_cast<std::size_t>(std::ranges::count_if(numbers, [at](const Number & number) { return number.begin < at; }));
    };
    return { before(begin), before(end) };
}

/** How far each number of the committed shader may be from the one the tool writes. **/
std::vector<double> allowances(const std::string & text, const std::vector<Number> & numbers) {
    std::vector<double> allowed;
    allowed.reserve(numbers.size());
    for (const Number & number : numbers) {
        allowed.push_back((number.value * kRounding) + 1.0e-9);
    }
    const auto [reach, reachEnd] = entriesOf(text, numbers, "ocio_reach_m_table_0");
    for (std::size_t i = reach; i < reachEnd; ++i) {
        allowed[i] += kReachStep;
    }
    const auto [cusp, cuspEnd] = entriesOf(text, numbers, "ocio_gamut_cusp_table_0");
    for (std::size_t i = cusp + 2; i < cuspEnd; i += 3) {
        allowed[i] = numbers[i].value * kHullRounding;
    }
    return allowed;
}

/**
 * How a shader differs from the committed one by more than rounding, or nothing when it does not.
 * It gives the number that is furthest out for what is allowed it, as both shaders have it.
 **/
std::string difference(const std::string & committed, const std::string & written) {
    const std::vector<Number> left = numbersOf(committed);
    const std::vector<Number> right = numbersOf(written);
    const std::string words = wordsOf(committed, left);
    const std::string otherWords = wordsOf(written, right);
    if (words != otherWords) {
        const auto at = static_cast<std::size_t>(std::ranges::mismatch(words, otherWords).in1 - words.begin());
        return "the text differs at \"" + words.substr(at, 60) + "\", where # is a number";
    }
    const std::vector<double> allowed = allowances(committed, left);
    std::size_t count = 0;
    std::size_t worst = 0;
    double furthest = 0.0;
    for (std::size_t i = 0; i < left.size(); ++i) {
        const double share = std::abs(left[i].value - right[i].value) / allowed[i];
        count += share > 1.0 ? 1 : 0;
        if (share > furthest) {
            furthest = share;
            worst = i;
        }
    }
    if (count == 0) {
        return "";
    }
    const double apart = std::abs(left[worst].value - right[worst].value);
    return std::format("{} of {} numbers differ. The furthest out is {}, which is written as {}. They are {:.3g} apart, {:.3g} of its size, and {:.3g} "
        "is allowed. It is at \"{}\"", count, left.size(), committed.substr(left[worst].begin, left[worst].end - left[worst].begin),
        written.substr(right[worst].begin, right[worst].end - right[worst].begin), apart, apart / left[worst].value, allowed[worst],
        committed.substr(left[worst].begin, 60));
}

/** The shader the renderer is built with. **/
std::string committedShader() {
    std::ifstream file(V3D_TONE_SHADER, std::ios::binary);
    return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
}

BOOST_AUTO_TEST_CASE(the_committed_tone_shader_is_what_the_tool_writes_test) {
    const std::string committed = committedShader();
    BOOST_TEST_REQUIRE(!committed.empty());
    const std::string wrong = difference(committed, displaylight::shader());
    BOOST_TEST(wrong.empty(), wrong << ". Run colour_displaylight to write the shader again");
}

/**
 * A table another processor rounds is the committed one, and a wrong table is not, however it is
 * wrong. What is said of a wrong one holds both numbers and how far apart they are.
 *
 * Passes before the change: the change is to the comparison, and the suite itself holds that.
 **/
BOOST_AUTO_TEST_CASE(a_wrong_tone_table_is_told_from_a_rounded_one_test) {
    const std::string committed = committedShader();
    const std::vector<Number> numbers = numbersOf(committed);
    const auto [reach, reachEnd] = entriesOf(committed, numbers, "ocio_reach_m_table_0");
    const auto [cusp, cuspEnd] = entriesOf(committed, numbers, "ocio_gamut_cusp_table_0");
    // one entry for each degree of hue, and three that wrap around
    BOOST_TEST_REQUIRE(reachEnd - reach == 363U);
    BOOST_TEST_REQUIRE(cuspEnd - cusp == 3U * 363U);
    const auto changed = [&committed, &numbers](std::size_t index, double by) {
        const Number & number = numbers[index];
        return difference(committed, std::string(committed).replace(number.begin, number.end - number.begin, std::format("{:#.9g}", number.value + by)));
    };
    BOOST_TEST(difference(committed, committed) == "");
    BOOST_TEST(changed(reach + 200, kReachStep) == "");
    BOOST_TEST(changed(reach + 200, -2.0 * kReachStep) != "");
    BOOST_TEST(changed(cusp, numbers[cusp].value * 2.0e-6) == "");
    BOOST_TEST(changed(cusp, numbers[cusp].value * 2.0e-5) != "");
    BOOST_TEST(changed(cusp + 1, numbers[cusp + 1].value * 2.0e-5) != "");
    BOOST_TEST(changed(cusp + 302, numbers[cusp + 302].value * 6.6e-4) == "");
    BOOST_TEST(changed(cusp + 302, numbers[cusp + 302].value * -1.1e-3) != "");
    BOOST_TEST(changed(reachEnd + 400, 1.0) != "");
    BOOST_TEST(difference(committed, committed + "}") != "");

    const std::string said = changed(cusp + 2, 0.01);
    const Number & gamma = numbers[cusp + 2];
    BOOST_TEST(said.contains(committed.substr(gamma.begin, gamma.end - gamma.begin)), said);
    BOOST_TEST(said.contains(std::format("{:#.9g}", gamma.value + 0.01)), said);
    BOOST_TEST(said.contains("0.01 apart"), said);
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
