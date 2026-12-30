/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

#include <boost/test/unit_test.hpp>

using v3d::animation::Curve;

namespace {

BOOST_AUTO_TEST_SUITE(curve_test)

/**
 * A curve with no keys is 0 everywhere, and one key holds its value everywhere.
 **/
BOOST_AUTO_TEST_CASE(curve_empty_and_single_test) {
    Curve curve;
    BOOST_CHECK(curve.empty());
    BOOST_CHECK_EQUAL(curve.sample(10.0F), 0.0F);

    curve.set(5.0F, 3.0F);
    BOOST_CHECK(!curve.empty());
    BOOST_CHECK_EQUAL(curve.sample(-100.0F), 3.0F);
    BOOST_CHECK_EQUAL(curve.sample(5.0F), 3.0F);
    BOOST_CHECK_EQUAL(curve.sample(100.0F), 3.0F);
}

/**
 * Each interpolation leaves its key as it says, and the end keys hold outside the curve.
 **/
BOOST_AUTO_TEST_CASE(curve_interpolation_test) {
    const std::vector<Curve::Key> keys{
        { .frame = 0.0F, .value = 0.0F, .interpolation = Curve::Interpolation::Linear },
        { .frame = 10.0F, .value = 10.0F, .interpolation = Curve::Interpolation::Step },
        { .frame = 20.0F, .value = 0.0F, .interpolation = Curve::Interpolation::Bezier },
        { .frame = 30.0F, .value = 10.0F } };
    const Curve curve(keys);

    BOOST_CHECK_CLOSE(curve.sample(2.5F), 2.5F, 0.001F);
    BOOST_CHECK_EQUAL(curve.sample(15.0F), 10.0F);
    BOOST_CHECK_EQUAL(curve.sample(19.9F), 10.0F);
    BOOST_CHECK_EQUAL(curve.sample(20.0F), 0.0F);
    BOOST_CHECK_EQUAL(curve.sample(-5.0F), 0.0F);
    BOOST_CHECK_EQUAL(curve.sample(35.0F), 10.0F);

    // the end keys are flat, so a cubic between them eases out and in, and is half way at
    // its middle
    BOOST_CHECK_CLOSE(curve.sample(25.0F), 5.0F, 0.001F);
    BOOST_CHECK_LT(curve.sample(21.0F), 1.0F);
    BOOST_CHECK_GT(curve.sample(29.0F), 9.0F);

    // a frame that is not finite reads as the first key
    BOOST_CHECK_EQUAL(curve.sample(std::numeric_limits<float>::quiet_NaN()), 0.0F);
}

/**
 * An automatic key between two others takes the slope through them, and a peak stays flat.
 **/
BOOST_AUTO_TEST_CASE(curve_automatic_slopes_test) {
    Curve rising;
    rising.set(0.0F, 0.0F);
    rising.set(20.0F, 10.0F);
    rising.set(10.0F, 4.0F);
    BOOST_REQUIRE_EQUAL(rising.keys().size(), 3U);
    BOOST_CHECK_CLOSE(rising.keys()[1].in, 0.5F, 0.001F);
    BOOST_CHECK_CLOSE(rising.keys()[1].out, 0.5F, 0.001F);
    BOOST_CHECK_EQUAL(rising.keys()[0].out, 0.0F);
    BOOST_CHECK_EQUAL(rising.keys()[2].in, 0.0F);

    // a key above both neighbours is a peak, and the curve never rises past it
    Curve peak;
    peak.set(0.0F, 0.0F);
    peak.set(10.0F, 5.0F);
    peak.set(20.0F, 0.0F);
    BOOST_CHECK_EQUAL(peak.keys()[1].out, 0.0F);
    for (int half = 0; half <= 40; half++) {
        BOOST_CHECK_LE(peak.sample(static_cast<float>(half) / 2.0F), 5.0F + 0.0001F);
    }

    // a key whose slopes were given keeps them when the keys around it change
    const std::vector<Curve::Key> keys{ { .frame = 0.0F, .value = 0.0F, .in = 2.0F, .out = 2.0F, .automatic = false },
        { .frame = 10.0F, .value = 1.0F } };
    Curve fixed(keys);
    fixed.set(5.0F, 3.0F);
    BOOST_CHECK_EQUAL(fixed.keys()[0].out, 2.0F);
}

/**
 * A key that differs from the next one in the last bit alone plays as one that holds its value,
 * whichever way the bit goes. The same holds for a key that differs so from the one before it.
 **/
BOOST_AUTO_TEST_CASE(curve_all_but_held_test) {
    constexpr float HELD = 12.0F;
    const auto furthest = [](const Curve& one, const Curve& other) {
        float most = 0.0F;
        for (int tenth = 0; tenth <= 300; tenth++) {
            const float frame = static_cast<float>(tenth) / 10.0F;
            most = std::max(most, std::fabs(one.sample(frame) - other.sample(frame)));
        }
        return most;
    };
    for (const float start : { 0.0F, 30.0F }) {
        for (const float toward : { 0.0F, 30.0F }) {
            BOOST_TEST_CONTEXT("from " << start << ", with the last bit toward " << toward) {
                const float nearly = std::nextafter(HELD, toward);
                const Curve held({ { .frame = 0.0F, .value = start }, { .frame = 10.0F, .value = HELD }, { .frame = 16.0F, .value = HELD },
                    { .frame = 30.0F, .value = start } });
                const Curve after({ { .frame = 0.0F, .value = start }, { .frame = 10.0F, .value = HELD }, { .frame = 16.0F, .value = nearly },
                    { .frame = 30.0F, .value = start } });
                const Curve before({ { .frame = 0.0F, .value = start }, { .frame = 10.0F, .value = nearly }, { .frame = 16.0F, .value = HELD },
                    { .frame = 30.0F, .value = start } });
                BOOST_CHECK_LT(furthest(after, held), 1e-5F);
                BOOST_CHECK_LT(furthest(before, held), 1e-5F);
            }
        }
    }
}

/**
 * An automatic key's slope is held to three times that of the flatter line beside it, rising and
 * falling. A key within that limit takes the slope through its neighbours.
 **/
BOOST_AUTO_TEST_CASE(curve_automatic_slope_limit_test) {
    for (const float sign : { 1.0F, -1.0F }) {
        // the lines beside the middle key slope by 0.1 and 2.9, and the line past it by 1.5
        const Curve arrivesFlat({ { .frame = 0.0F, .value = 0.0F }, { .frame = 10.0F, .value = sign * 1.0F }, { .frame = 20.0F, .value = sign * 30.0F } });
        BOOST_CHECK_CLOSE(arrivesFlat.keys()[1].in, sign * 0.3F, 0.001F);
        BOOST_CHECK_CLOSE(arrivesFlat.keys()[1].out, sign * 0.3F, 0.001F);
        const Curve leavesFlat({ { .frame = 0.0F, .value = 0.0F }, { .frame = 10.0F, .value = sign * 29.0F }, { .frame = 20.0F, .value = sign * 30.0F } });
        BOOST_CHECK_CLOSE(leavesFlat.keys()[1].in, sign * 0.3F, 0.001F);
        BOOST_CHECK_CLOSE(leavesFlat.keys()[1].out, sign * 0.3F, 0.001F);
        // 1 and 2 beside it, and 1.5 past it
        const Curve within({ { .frame = 0.0F, .value = 0.0F }, { .frame = 10.0F, .value = sign * 10.0F }, { .frame = 20.0F, .value = sign * 30.0F } });
        BOOST_CHECK_CLOSE(within.keys()[1].out, sign * 1.5F, 0.001F);
    }
}

/**
 * A curve of automatic keys stays between each two keys next to each other, however unevenly they
 * are spaced and however much one step is steeper than the next.
 **/
BOOST_AUTO_TEST_CASE(curve_stays_between_its_keys_test) {
    // NOLINTNEXTLINE(bugprone-random-generator-seed) - every run tries the same curves
    std::mt19937 random(7U);
    // a whole number below a limit, the same on every standard library
    const auto below = [&random](std::uint32_t limit) { return static_cast<float>(random() % limit); };
    for (int made = 0; made < 500; made++) {
        std::vector<Curve::Key> keys;
        float frame = 0.0F;
        float value = 0.0F;
        for (int key = 0; key < 12; key++) {
            keys.push_back({ .frame = frame, .value = value });
            frame += (below(400U) + 1.0F) / 10.0F;
            // from 0.001 to 100 either way, and sometimes nothing
            value += (below(3U) - 1.0F) * std::pow(10.0F, below(6U) - 3.0F) * (1.0F + (below(100U) / 100.0F));
        }
        const Curve curve(keys);
        for (std::size_t key = 0; key + 1 < keys.size(); key++) {
            const float least = std::min(keys[key].value, keys[key + 1].value);
            const float most = std::max(keys[key].value, keys[key + 1].value);
            const float rounding = 1e-6F * (1.0F + std::max(std::fabs(least), std::fabs(most)));
            for (int part = 1; part < 32; part++) {
                const float at = keys[key].frame + ((keys[key + 1].frame - keys[key].frame) * static_cast<float>(part) / 32.0F);
                const float sampled = curve.sample(at);
                BOOST_REQUIRE_GE(sampled, least - rounding);
                BOOST_REQUIRE_LE(sampled, most + rounding);
            }
        }
    }
}

/**
 * A key set on a frame that has one replaces its value and keeps its kind, and removing a key
 * takes only that one.
 **/
BOOST_AUTO_TEST_CASE(curve_set_and_remove_test) {
    Curve curve;
    curve.set(10.0F, 1.0F);
    curve.set(0.0F, 0.0F);
    curve.set(20.0F, 2.0F);
    BOOST_REQUIRE_EQUAL(curve.keys().size(), 3U);
    BOOST_CHECK_EQUAL(curve.keys()[0].frame, 0.0F);
    BOOST_CHECK_EQUAL(curve.keys()[2].frame, 20.0F);

    std::vector<Curve::Key> keys = curve.keys();
    keys[1].interpolation = Curve::Interpolation::Step;
    curve = Curve(keys);
    curve.set(10.0F + (Curve::SAME_FRAME / 2.0F), 7.0F);
    BOOST_REQUIRE_EQUAL(curve.keys().size(), 3U);
    BOOST_CHECK_EQUAL(curve.keys()[1].value, 7.0F);
    BOOST_CHECK(curve.keys()[1].interpolation == Curve::Interpolation::Step);

    BOOST_CHECK(curve.remove(10.0F));
    BOOST_CHECK(!curve.remove(10.0F));
    BOOST_CHECK_EQUAL(curve.keys().size(), 2U);
    BOOST_CHECK_CLOSE(curve.sample(10.0F), 1.0F, 0.001F);
}

/**
 * Keys out of order, on one frame, or not finite make no curve.
 **/
/**
 * Moving keys keeps each one's value and interpolation, keeps them in order, and replaces a key
 * that stays on a frame a moved one lands on.
 **/
BOOST_AUTO_TEST_CASE(curve_shift_test) {
    Curve curve({ { .frame = 1.0F, .value = 10.0F, .interpolation = Curve::Interpolation::Step },
        { .frame = 5.0F, .value = 50.0F }, { .frame = 9.0F, .value = 90.0F } });

    // the first key moves past the second, and the curve stays in rising frame
    BOOST_CHECK_EQUAL(curve.shift({ 1.0F }, 6.0F), 1U);
    BOOST_REQUIRE_EQUAL(curve.keys().size(), 3U);
    BOOST_CHECK_EQUAL(curve.keys()[0].frame, 5.0F);
    BOOST_CHECK_EQUAL(curve.keys()[1].frame, 7.0F);
    BOOST_CHECK_EQUAL(curve.keys()[1].value, 10.0F);
    BOOST_CHECK(curve.keys()[1].interpolation == Curve::Interpolation::Step);

    // a moved key replaces the one that stays on the frame it lands on
    BOOST_CHECK_EQUAL(curve.shift({ 5.0F }, 4.0F), 1U);
    BOOST_REQUIRE_EQUAL(curve.keys().size(), 2U);
    BOOST_CHECK_EQUAL(curve.keys()[1].frame, 9.0F);
    BOOST_CHECK_EQUAL(curve.keys()[1].value, 50.0F);

    // a frame with no key, or an offset that is not finite, moves nothing
    BOOST_CHECK_EQUAL(curve.shift({ 3.0F }, 1.0F), 0U);
    BOOST_CHECK_EQUAL(curve.shift({ 7.0F }, std::numeric_limits<float>::infinity()), 0U);
    BOOST_CHECK_EQUAL(curve.keys()[0].frame, 7.0F);
}

BOOST_AUTO_TEST_CASE(curve_slopes_test) {
    Curve curve({ { .frame = 0.0F, .value = 0.0F }, { .frame = 10.0F, .value = 10.0F }, { .frame = 20.0F, .value = 0.0F } });

    // the peak is flat while automatic, and keeps the slopes it is given after
    BOOST_CHECK_EQUAL(curve.keys()[1].out, 0.0F);
    BOOST_CHECK(curve.slopes(10.0F, { .in = 2.0F, .out = -1.0F }));
    BOOST_CHECK(!curve.keys()[1].automatic);
    BOOST_CHECK_EQUAL(curve.keys()[1].in, 2.0F);
    BOOST_CHECK_EQUAL(curve.keys()[1].out, -1.0F);

    // a change to the keys around it works out the automatic keys again, and leaves it alone
    curve.set(20.0F, 5.0F);
    BOOST_CHECK_EQUAL(curve.keys()[1].in, 2.0F);
    BOOST_CHECK_EQUAL(curve.keys()[1].out, -1.0F);
    BOOST_CHECK_CLOSE(curve.sample(11.0F), 9.0F, 5.0F);

    // a frame with no key, or a slope that is not finite, changes nothing
    BOOST_CHECK(!curve.slopes(5.0F, { .in = 1.0F, .out = 1.0F }));
    BOOST_CHECK(!curve.slopes(0.0F, { .in = std::numeric_limits<float>::quiet_NaN(), .out = 1.0F }));
    BOOST_CHECK(curve.keys()[0].automatic);
}

BOOST_AUTO_TEST_CASE(curve_rejects_bad_keys_test) {
    BOOST_CHECK_THROW(Curve({ { .frame = 2.0F }, { .frame = 1.0F } }), std::invalid_argument);
    BOOST_CHECK_THROW(Curve({ { .frame = 1.0F }, { .frame = 1.0F } }), std::invalid_argument);
    BOOST_CHECK_THROW(Curve({ { .frame = 1.0F, .value = std::numeric_limits<float>::infinity() } }),
        std::invalid_argument);
    BOOST_CHECK_NO_THROW(Curve(std::vector<Curve::Key>{}));
}

/**
 * Keys a curve refuses are refused with the reason, naming the key, before any curve is made.
 **/
BOOST_AUTO_TEST_CASE(curve_says_why_it_refuses_keys_test) {
    const std::expected<void, v3d::type::Failure> backwards = Curve::validate({ { .frame = 1.0F }, { .frame = 3.0F }, { .frame = 2.0F } });
    BOOST_REQUIRE(!backwards);
    BOOST_CHECK_EQUAL(backwards.error().reason, "the key at index 2 does not come after the one before it");

    const std::expected<void, v3d::type::Failure> infinite =
        Curve::validate({ { .frame = 1.0F, .value = std::numeric_limits<float>::infinity() } });
    BOOST_REQUIRE(!infinite);
    BOOST_CHECK_EQUAL(infinite.error().reason, "the key at index 0 is not finite");

    BOOST_CHECK(Curve::validate({ { .frame = 1.0F }, { .frame = 2.0F } }).has_value());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
