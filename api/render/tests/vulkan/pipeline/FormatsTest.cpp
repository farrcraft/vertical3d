/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/render/realtime/vulkan/pipeline/Formats.h>

#include <boost/test/unit_test.hpp>

using v3d::render::realtime::vulkan::pipeline::encodesSrgb;
using v3d::render::realtime::vulkan::pipeline::holdsLight;

namespace {

BOOST_AUTO_TEST_SUITE(formats_test)

/**
 * Every 8-bit _SRGB colour format encodes. B8G8R8A8_SRGB is the usual swapchain format, so a
 * quad drawn straight to the window is decoded first.
 **/
BOOST_AUTO_TEST_CASE(an_srgb_format_encodes) {
    BOOST_TEST(encodesSrgb(VK_FORMAT_R8_SRGB));
    BOOST_TEST(encodesSrgb(VK_FORMAT_R8G8_SRGB));
    BOOST_TEST(encodesSrgb(VK_FORMAT_R8G8B8_SRGB));
    BOOST_TEST(encodesSrgb(VK_FORMAT_B8G8R8_SRGB));
    BOOST_TEST(encodesSrgb(VK_FORMAT_R8G8B8A8_SRGB));
    BOOST_TEST(encodesSrgb(VK_FORMAT_B8G8R8A8_SRGB));
    BOOST_TEST(encodesSrgb(VK_FORMAT_A8B8G8R8_SRGB_PACK32));
}

/**
 * A format that stores what it is given does not encode. That covers the UNORM twins of the
 * formats above, a float target and VK_FORMAT_UNDEFINED.
 **/
BOOST_AUTO_TEST_CASE(any_other_format_stores_what_it_is_given) {
    BOOST_TEST(!encodesSrgb(VK_FORMAT_R8G8B8A8_UNORM));
    BOOST_TEST(!encodesSrgb(VK_FORMAT_B8G8R8A8_UNORM));
    BOOST_TEST(!encodesSrgb(VK_FORMAT_A8B8G8R8_UNORM_PACK32));
    BOOST_TEST(!encodesSrgb(VK_FORMAT_R16G16B16A16_SFLOAT));
    BOOST_TEST(!encodesSrgb(VK_FORMAT_UNDEFINED));
}

/**
 * The _SRGB formats and the half float one hold linear light. A UNORM format holds display
 * values, and so does a format a scene cannot be drawn into.
 **/
BOOST_AUTO_TEST_CASE(the_srgb_and_half_float_formats_hold_light) {
    BOOST_TEST(holdsLight(VK_FORMAT_R8G8B8A8_SRGB));
    BOOST_TEST(holdsLight(VK_FORMAT_B8G8R8A8_SRGB));
    BOOST_TEST(holdsLight(VK_FORMAT_R16G16B16A16_SFLOAT));
    BOOST_TEST(!holdsLight(VK_FORMAT_R8G8B8A8_UNORM));
    BOOST_TEST(!holdsLight(VK_FORMAT_B8G8R8A8_UNORM));
    BOOST_TEST(!holdsLight(VK_FORMAT_R32G32B32A32_SFLOAT));
    BOOST_TEST(!holdsLight(VK_FORMAT_UNDEFINED));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
