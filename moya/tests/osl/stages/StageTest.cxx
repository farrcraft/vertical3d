/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/osl/support/Pictures.h>

#include <cstddef>

#include <boost/test/unit_test.hpp>

namespace {

using v3d::moya::tracing::osl::apart;
using v3d::moya::tracing::osl::Picture;
using v3d::moya::tracing::osl::rendered;

// a stage whose materials name OSL shaders by their files renders through moya.exe as its RIB file
// does: a pattern of bands that feeds OpenPBR's base colour, and a surface written in OSL
BOOST_AUTO_TEST_CASE(moya_osl_a_stage_renders_as_its_rib_file_test) {
    const Picture usd = rendered("data/materials/materials-osl.usda");
    const Picture rib = rendered("data/materials/materials-osl.rib");
    // the two draw the same samples, so the pictures differ only where the camera's mirror rounds
    BOOST_TEST(apart(usd, rib) < 1.0e-4F);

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
