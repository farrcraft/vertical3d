/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/outline/Trace.h>

#include <api/image/Image.h>
#include <api/image/outline/Settings.h>
#include <api/type/Failure.h>
#include <api/type/Random.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/packing.hpp>
#include <glm/vec2.hpp>

namespace {

using v3d::image::Image;
using v3d::image::outline::Polygon;
using v3d::image::outline::Settings;

/** A picture drawn with characters: # is an opaque pixel, and any other is a clear one. **/
using Rows = std::vector<std::string>;

void opaque(Image* image, const glm::uvec2& pixel) {
    image->values<std::uint8_t>()[(((static_cast<std::size_t>(pixel.y) * image->width()) + pixel.x) * 4) + 3] = 255;
}

bool isOpaque(const Image& image, const glm::uvec2& pixel) {
    return image.values<std::uint8_t>()[(((static_cast<std::size_t>(pixel.y) * image.width()) + pixel.x) * 4) + 3] != 0;
}

/** Paint every pixel whose centre is inside a disc. **/
void disc(Image* image, const glm::vec2& centre, float radius) {
    for (unsigned int y = 0; y < image->height(); ++y) {
        for (unsigned int x = 0; x < image->width(); ++x) {
            if (glm::distance(glm::vec2(x, y) + 0.5F, centre) <= radius) {
                opaque(image, {x, y});
            }
        }
    }
}

std::vector<Polygon> traced(const Image& image, const Settings& settings) {
    const std::expected<std::vector<Polygon>, v3d::type::Failure> outlines = v3d::image::outline::trace(image, settings);
    BOOST_REQUIRE(outlines.has_value());
    return *outlines;
}

std::vector<Polygon> traced(const Rows& rows, const Settings& settings) {
    Image image(glm::uvec2(rows.front().size(), rows.size()), 32);
    for (unsigned int y = 0; y < image.height(); ++y) {
        for (unsigned int x = 0; x < image.width(); ++x) {
            if (rows[y][x] == '#') {
                opaque(&image, {x, y});
            }
        }
    }
    return traced(image, settings);
}

/** Above 0 when the path through three points turns left as the picture is seen. **/
double turn(const glm::dvec2& from, const glm::dvec2& through, const glm::dvec2& to) {
    const glm::dvec2 along = through - from;
    const glm::dvec2 across = to - from;
    return (along.y * across.x) - (along.x * across.y);
}

/** The area inside an outline, above 0 when it runs anticlockwise as the picture is seen. **/
double area(const Polygon& outline) {
    double twice = 0.0;
    for (std::size_t i = 0; i < outline.size(); ++i) {
        twice += turn(glm::dvec2(0.0), outline[i], outline[(i + 1) % outline.size()]);
    }
    return twice / 2.0;
}

double away(const glm::dvec2& point, const glm::dvec2& from, const glm::dvec2& to) {
    const glm::dvec2 along = to - from;
    return glm::distance(point, from + (along * glm::clamp(glm::dot(point - from, along) / glm::dot(along, along), 0.0, 1.0)));
}

/** Whether a point is on an edge. The coordinates are 32nds of a pixel, so it is exact. **/
bool isOn(const glm::dvec2& point, const glm::dvec2& from, const glm::dvec2& to) {
    return turn(from, to, point) == 0.0 && point == glm::clamp(point, glm::min(from, to), glm::max(from, to));
}

/** Whether two edges share a point. **/
bool touch(const glm::dvec2& first, const glm::dvec2& second, const glm::dvec2& third, const glm::dvec2& fourth) {
    const double thirdSide = turn(first, second, third);
    const double fourthSide = turn(first, second, fourth);
    const double firstSide = turn(third, fourth, first);
    const double secondSide = turn(third, fourth, second);
    if (thirdSide * fourthSide < 0.0 && firstSide * secondSide < 0.0) {
        return true;
    }
    return isOn(third, first, second) || isOn(fourth, first, second) || isOn(first, third, fourth) || isOn(second, third, fourth);
}

/** Whether a point is inside an outline or on it. **/
bool holds(const Polygon& outline, const glm::dvec2& point) {
    bool inside = false;
    for (std::size_t i = 0; i < outline.size(); ++i) {
        const glm::dvec2 from(outline[i]);
        const glm::dvec2 to(outline[(i + 1) % outline.size()]);
        if (isOn(point, from, to)) {
            return true;
        }
        if ((from.y > point.y) != (to.y > point.y) && point.x < from.x + ((point.y - from.y) * (to.x - from.x) / (to.y - from.y))) {
            inside = !inside;
        }
    }
    return inside;
}

/** Count the pairs of edges, of one outline or of two, that share a point they should not. **/
std::size_t crossings(const std::vector<Polygon>& outlines) {
    std::size_t count = 0;
    for (std::size_t first = 0; first < outlines.size(); ++first) {
        for (std::size_t second = first; second < outlines.size(); ++second) {
            const Polygon& one = outlines[first];
            const Polygon& two = outlines[second];
            for (std::size_t i = 0; i < one.size(); ++i) {
                for (std::size_t j = first == second ? i + 1 : 0; j < two.size(); ++j) {
                    const bool beside = first == second && (j == i + 1 || (i == 0 && j + 1 == two.size()));
                    if (!beside && touch(one[i], one[(i + 1) % one.size()], two[j], two[(j + 1) % two.size()])) {
                        ++count;
                    }
                }
            }
        }
    }
    return count;
}

/** Count the opaque pixels with a corner outside every outline. **/
std::size_t leftOutside(const Image& image, const std::vector<Polygon>& outlines) {
    std::size_t count = 0;
    for (unsigned int y = 0; y < image.height(); ++y) {
        for (unsigned int x = 0; x < image.width(); ++x) {
            const glm::dvec2 pixel(x, y);
            if (isOpaque(image, {x, y}) && std::ranges::none_of(outlines, [&pixel](const Polygon& outline) {
                    return holds(outline, pixel) && holds(outline, pixel + glm::dvec2(1.0, 0.0)) &&
                        holds(outline, pixel + glm::dvec2(0.0, 1.0)) && holds(outline, pixel + 1.0); })) {
                ++count;
            }
        }
    }
    return count;
}

/** Check that a polygon has exactly these corners, whichever it starts from. **/
void checkCorners(Polygon outline, const Polygon& expected) {
    BOOST_REQUIRE_EQUAL(outline.size(), expected.size());
    const auto first = std::ranges::find(outline, expected.front());
    BOOST_REQUIRE((first != outline.end()));
    std::ranges::rotate(outline, first);
    for (std::size_t i = 0; i < expected.size(); ++i) {
        BOOST_CHECK_EQUAL(outline[i].x, expected[i].x);
        BOOST_CHECK_EQUAL(outline[i].y, expected[i].y);
    }
}

/** A rectangle's outline is its four corners, anticlockwise, and padding moves its sides. **/
BOOST_AUTO_TEST_CASE(outline_a_rectangle_is_its_corners) {
    Image image(glm::uvec2(20, 16), 32);
    for (unsigned int y = 5; y < 11; ++y) {
        for (unsigned int x = 6; x < 14; ++x) {
            opaque(&image, {x, y});
        }
    }
    const std::vector<Polygon> exact = traced(image, {.tolerance = 1.0F, .padding = 0});
    BOOST_REQUIRE_EQUAL(exact.size(), 1U);
    checkCorners(exact.front(), {{6, 5}, {6, 11}, {14, 11}, {14, 5}});
    BOOST_CHECK_EQUAL(area(exact.front()), 48.0);

    const std::vector<Polygon> inset = traced(image, {.tolerance = 1.0F, .padding = -2, .speck = 0});
    BOOST_REQUIRE_EQUAL(inset.size(), 1U);
    checkCorners(inset.front(), {{8, 7}, {8, 9}, {12, 9}, {12, 7}});
    BOOST_CHECK(traced(image, {.padding = -3, .speck = 0}).empty());
    BOOST_CHECK(traced(image, {.padding = std::numeric_limits<int>::min()}).empty());

    // the padding is round at the corners, and the outline never nearer than it
    const std::vector<Polygon> padded = traced(image, {.tolerance = 0.0F, .padding = 3});
    BOOST_REQUIRE_EQUAL(padded.size(), 1U);
    for (const glm::vec2& point : padded.front()) {
        const glm::vec2 nearest = glm::clamp(point, glm::vec2(6, 5), glm::vec2(14, 11));
        BOOST_CHECK_GE(glm::distance(point, nearest), 3.0F);
        BOOST_CHECK_LT(glm::distance(point, nearest), 4.5F);
    }
}

BOOST_AUTO_TEST_CASE(outline_each_island_has_one) {
    const Settings settings{.padding = 0, .speck = 0};
    const std::vector<Polygon> apart = traced(Rows{
        "........",
        ".##.....",
        ".##..##.",
        ".....##.",
        "........"}, settings);
    BOOST_REQUIRE_EQUAL(apart.size(), 2U);
    checkCorners(apart[0], {{1, 1}, {1, 3}, {3, 3}, {3, 1}});
    checkCorners(apart[1], {{5, 2}, {5, 4}, {7, 4}, {7, 2}});

    // padding that meets makes one island of two
    const std::vector<Polygon> joined = traced(Rows{
        "........",
        ".##.....",
        ".##..##.",
        ".....##.",
        "........"}, {.padding = 1, .speck = 0});
    BOOST_CHECK_EQUAL(joined.size(), 1U);
}

/** Pixels that touch at a corner are one island, whose outline does not touch itself there. **/
BOOST_AUTO_TEST_CASE(outline_pixels_that_touch_at_a_corner_are_one_island) {
    for (const float tolerance : { 0.0F, 0.5F, 2.0F }) {
        const std::vector<Polygon> outlines = traced(Rows{
            "#...#",
            ".#.#.",
            "..#..",
            ".#.#.",
            "#...#"}, {.tolerance = tolerance, .padding = 0, .speck = 0});
        BOOST_REQUIRE_EQUAL(outlines.size(), 1U);
        BOOST_CHECK_EQUAL(crossings(outlines), 0U);
        BOOST_CHECK_GE(area(outlines.front()), 9.0);
    }
}

/** A hole is filled, with any paint inside it, and so is one that opens only at a corner. **/
BOOST_AUTO_TEST_CASE(outline_holes_are_filled) {
    const std::vector<Polygon> ring = traced(Rows{
        "#######",
        "#.....#",
        "#..#..#",
        "#.....#",
        "#######"}, {.padding = 0});
    BOOST_REQUIRE_EQUAL(ring.size(), 1U);
    checkCorners(ring.front(), {{0, 0}, {0, 5}, {7, 5}, {7, 0}});

    const std::vector<Polygon> corner = traced(Rows{
        "###",
        "#.#",
        "##."}, {.tolerance = 0.0F, .padding = 0, .speck = 0});
    BOOST_REQUIRE_EQUAL(corner.size(), 1U);
    BOOST_CHECK_GE(area(corner.front()), 8.0);
    BOOST_CHECK_LT(area(corner.front()), 9.0);
}

/** Paint that reaches the image's sides is outlined along them, and padding does not pass them. **/
BOOST_AUTO_TEST_CASE(outline_stays_inside_the_image) {
    Image image(glm::uvec2(40, 30), 32);
    disc(&image, {4.0F, 15.0F}, 13.0F);
    disc(&image, {38.0F, 28.0F}, 8.0F);
    for (const int padding : { 0, 1, 5, 1000 }) {
        const std::vector<Polygon> outlines = traced(image, {.tolerance = 3.0F, .padding = padding});
        BOOST_REQUIRE(!outlines.empty());
        BOOST_CHECK_EQUAL(leftOutside(image, outlines), 0U);
        for (const Polygon& outline : outlines) {
            for (const glm::vec2& point : outline) {
                BOOST_CHECK((point == glm::clamp(point, glm::vec2(0), glm::vec2(40, 30))));
            }
        }
    }
    const std::vector<Polygon> whole = traced(image, {.padding = 1000});
    BOOST_REQUIRE_EQUAL(whole.size(), 1U);
    checkCorners(whole.front(), {{0, 0}, {0, 30}, {40, 30}, {40, 0}});
}

BOOST_AUTO_TEST_CASE(outline_an_image_with_nothing_painted_has_none) {
    BOOST_CHECK(traced(Rows{"....", "...."}, {}).empty());
    BOOST_CHECK(traced(Rows{"....", "...."}, {.padding = 4, .speck = 0}).empty());
    BOOST_CHECK(traced(Image(), {}).empty());
}

/** A speck is counted before the padding is added to it. **/
BOOST_AUTO_TEST_CASE(outline_specks_are_dropped) {
    const Rows rows{
        "##......",
        "##......",
        "......#.",
        "........"};
    BOOST_CHECK_EQUAL(traced(rows, {.padding = 0, .speck = 1}).size(), 2U);
    BOOST_CHECK_EQUAL(traced(rows, {.padding = 0, .speck = 4}).size(), 1U);
    BOOST_CHECK(traced(rows, {.padding = 2, .speck = 5}).empty());
}

/** A pixel at the threshold is not painted, whatever its channels are stored as. **/
BOOST_AUTO_TEST_CASE(outline_the_threshold_reads_every_channel_type) {
    const Settings settings{.threshold = 0.5F, .padding = 0, .speck = 0};
    const glm::uvec2 size(3, 1);

    Image bytes(size, Image::Format::RGBA, Image::ChannelType::Integer8);
    bytes.values<std::uint8_t>()[3] = 127;
    bytes.values<std::uint8_t>()[7] = 128;
    Image words(size, Image::Format::RGBA, Image::ChannelType::Integer16);
    words.values<std::uint16_t>()[3] = 32767;
    words.values<std::uint16_t>()[7] = 32768;
    Image halves(size, Image::Format::RGBA, Image::ChannelType::Half);
    halves.values<std::uint16_t>()[3] = glm::packHalf1x16(0.5F);
    halves.values<std::uint16_t>()[7] = glm::packHalf1x16(0.51F);
    Image floats(size, Image::Format::RGBA, Image::ChannelType::Float);
    floats.values<float>()[3] = 0.5F;
    floats.values<float>()[7] = 0.51F;
    floats.values<float>()[11] = std::numeric_limits<float>::quiet_NaN();
    for (const Image* image : { &bytes, &words, &halves, &floats }) {
        const std::vector<Polygon> outlines = traced(*image, settings);
        BOOST_REQUIRE_EQUAL(outlines.size(), 1U);
        checkCorners(outlines.front(), {{1, 0}, {1, 1}, {2, 1}, {2, 0}});
    }
}

BOOST_AUTO_TEST_CASE(outline_an_image_with_no_alpha_is_painted_all_over) {
    for (const std::uint8_t depth : { std::uint8_t{8}, std::uint8_t{24} }) {
        const std::vector<Polygon> outlines = traced(Image(glm::uvec2(9, 5), depth), {});
        BOOST_REQUIRE_EQUAL(outlines.size(), 1U);
        checkCorners(outlines.front(), {{0, 0}, {0, 5}, {9, 5}, {9, 0}});
    }
}

/** A larger tolerance gives fewer points, and no outline is further from the paint than it. **/
BOOST_AUTO_TEST_CASE(outline_keeps_to_the_tolerance) {
    Image image(glm::uvec2(140, 140), 32);
    disc(&image, {70.0F, 70.0F}, 50.0F);
    const std::vector<Polygon> exact = traced(image, {.tolerance = 0.0F, .padding = 0});
    BOOST_REQUIRE_EQUAL(exact.size(), 1U);
    std::size_t points = exact.front().size();
    for (const float tolerance : { 1.0F, 3.0F, 8.0F }) {
        const std::vector<Polygon> outlines = traced(image, {.tolerance = tolerance, .padding = 0});
        BOOST_REQUIRE_EQUAL(outlines.size(), 1U);
        const Polygon& outline = outlines.front();
        BOOST_CHECK_LT(outline.size(), points);
        points = outline.size();
        BOOST_CHECK_EQUAL(leftOutside(image, outlines), 0U);
        double furthest = 0.0;
        for (std::size_t i = 0; i < outline.size(); ++i) {
            for (int step = 0; step < 32; ++step) {
                const glm::dvec2 point = glm::mix(glm::dvec2(outline[i]), glm::dvec2(outline[(i + 1) % outline.size()]), step / 32.0);
                double nearest = std::numeric_limits<double>::max();
                for (std::size_t j = 0; j < exact.front().size(); ++j) {
                    nearest = std::min(nearest, away(point, exact.front()[j], exact.front()[(j + 1) % exact.front().size()]));
                }
                furthest = std::max(furthest, nearest);
            }
        }
        BOOST_CHECK_LE(furthest, static_cast<double>(tolerance));
    }
    // eight sides touching a circle of this radius stand off from it by 4.1 pixels at their corners
    BOOST_CHECK_LE(points, 8U);
}

/** Shapes of every kind leave no paint outside, and no outline touches itself or another. **/
BOOST_AUTO_TEST_CASE(outline_random_shapes_are_held_by_outlines_that_never_touch) {
    v3d::type::Random random(7);
    for (int round = 0; round < 12; ++round) {
        Image image(glm::uvec2(30, 24), 32);
        for (int i = 0; i < 5; ++i) {
            disc(&image, {random.range(0.0F, 30.0F), random.range(0.0F, 24.0F)}, random.range(0.5F, 6.0F));
        }
        // loose pixels, up to half of the image, touch at many corners
        const float density = random.range(0.0F, 0.5F);
        for (unsigned int y = 0; y < image.height(); ++y) {
            for (unsigned int x = 0; x < image.width(); ++x) {
                if (random.range(0.0F, 1.0F) < density) {
                    opaque(&image, {x, y});
                }
            }
        }
        for (const float tolerance : { 0.0F, 0.6F, 2.0F, 12.0F }) {
            const std::vector<Polygon> outlines = traced(image, {.tolerance = tolerance, .padding = round % 3, .speck = 0});
            BOOST_CHECK_EQUAL(crossings(outlines), 0U);
            BOOST_CHECK_EQUAL(leftOutside(image, outlines), 0U);
            BOOST_CHECK(std::ranges::all_of(outlines, [](const Polygon& outline) { return outline.size() >= 3 && area(outline) > 0.0; }));
        }
    }
}

BOOST_AUTO_TEST_CASE(outline_settings_out_of_range_are_refused) {
    const Image image(glm::uvec2(4, 4), 32);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();
    for (const Settings& settings : { Settings{.threshold = -0.1F}, Settings{.threshold = 1.1F}, Settings{.threshold = nan},
             Settings{.tolerance = -1.0F}, Settings{.tolerance = nan}, Settings{.tolerance = infinity} }) {
        const auto outlines = v3d::image::outline::trace(image, settings);
        BOOST_REQUIRE(!outlines.has_value());
        BOOST_CHECK(outlines.error().reason.starts_with("Could not trace the image: "));
    }
    BOOST_CHECK(!v3d::image::outline::trace(Image(glm::uvec2(524289, 1), 8), {}).has_value());
}

};  // namespace
