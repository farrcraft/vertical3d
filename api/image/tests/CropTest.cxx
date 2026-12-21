/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Crop.h>

#include <api/image/Compare.h>
#include <api/image/TextureAtlas.h>
#include <api/log/Logger.h>

#include <cstddef>
#include <span>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>

namespace {

/**
 * An image whose every byte is a different value, so a crop that reads the wrong row or
 * the wrong column cannot land on the right answer by coincidence.
 **/
boost::shared_ptr<v3d::image::Image> painted(const glm::uvec2& size, unsigned char seed) {
    const unsigned int width = size.x;
    const unsigned int height = size.y;
    boost::shared_ptr<v3d::image::Image> image = boost::make_shared<v3d::image::Image>(glm::uvec2(width, height), 24);
    for (unsigned int i = 0; i < width * height * 3; ++i) {
        (*image)[i] = static_cast<unsigned char>(seed + i);
    }
    return image;
}

boost::shared_ptr<v3d::log::Logger> logger() {
    return boost::make_shared<v3d::log::Logger>();
}

BOOST_AUTO_TEST_CASE(crop_cuts_the_rectangle_asked_for) {
    const boost::shared_ptr<v3d::image::Image> source = painted(glm::uvec2(4, 4), 0);
    const boost::shared_ptr<v3d::image::Image> cut = v3d::image::crop(*source, 1, 1, 2, 2);

    BOOST_REQUIRE(cut);
    BOOST_CHECK_EQUAL(cut->width(), 2U);
    BOOST_CHECK_EQUAL(cut->height(), 2U);
    BOOST_CHECK_EQUAL(cut->bpp(), source->bpp());

    for (unsigned int row = 0; row < 2; ++row) {
        for (unsigned int byte = 0; byte < 2 * 3; ++byte) {
            const unsigned int from = ((((1 + row) * 4) + 1) * 3) + byte;
            BOOST_CHECK_EQUAL(static_cast<int>((*cut)[(row * 2 * 3) + byte]),
                static_cast<int>((*source)[from]));
        }
    }
}

/** A crop keeps the channel type of its source, and cuts whole channels of any width. **/
BOOST_AUTO_TEST_CASE(crop_keeps_the_channel_type) {
    using v3d::image::Image;
    Image source(glm::uvec2(3, 3), Image::Format::Grey, Image::ChannelType::Float);
    for (std::size_t i = 0; i < 9; ++i) {
        source.values<float>()[i] = static_cast<float>(i) + 0.5F;
    }
    const boost::shared_ptr<Image> cut = v3d::image::crop(source, 1, 1, 2, 2);
    BOOST_REQUIRE(cut);
    BOOST_CHECK((cut->format() == Image::Format::Grey));
    BOOST_CHECK((cut->channelType() == Image::ChannelType::Float));
    const float expected[] = { 4.5F, 5.5F, 7.5F, 8.5F };
    const std::span<const float> found = cut->values<float>();
    BOOST_CHECK_EQUAL_COLLECTIONS(found.begin(), found.end(), expected, expected + 4);
}

BOOST_AUTO_TEST_CASE(crop_of_the_whole_image_is_the_image) {
    const boost::shared_ptr<v3d::image::Image> source = painted(glm::uvec2(5, 3), 40);
    const boost::shared_ptr<v3d::image::Image> cut = v3d::image::crop(*source, 0, 0, 5, 3);

    BOOST_REQUIRE(cut);
    BOOST_CHECK(v3d::image::compare(*cut, *source, 0).match);
}

/**
 * A rectangle that is not wholly inside the source is refused rather than clamped. Reading
 * past the end of a row returns the start of the next one, so it produces wrong pixels
 * rather than an error. Clamping would return an image of a size nobody requested.
 **/
BOOST_AUTO_TEST_CASE(crop_refuses_what_it_cannot_cut) {
    const boost::shared_ptr<v3d::image::Image> source = painted(glm::uvec2(4, 4), 0);

    BOOST_CHECK(!v3d::image::crop(*source, 3, 0, 2, 1));
    BOOST_CHECK(!v3d::image::crop(*source, 0, 3, 1, 2));
    BOOST_CHECK(!v3d::image::crop(*source, 4, 0, 1, 1));
    BOOST_CHECK(!v3d::image::crop(*source, 0, 0, 0, 1));
    BOOST_CHECK(!v3d::image::crop(*source, 0, 0, 1, 0));

    // an offset near the top of the range must not wrap its way into fitting
    BOOST_CHECK(!v3d::image::crop(*source, 0xFFFFFFFF, 0, 2, 1));
    BOOST_CHECK(!v3d::image::crop(*source, 0, 0, 0xFFFFFFFF, 1));
}

/**
 * A sprite blitted into an atlas comes back out of it unchanged, so a sheet packed with
 * TextureAtlas can be unpacked with crop().
 **/
BOOST_AUTO_TEST_CASE(crop_is_the_inverse_of_an_atlas_blit) {
    v3d::image::TextureAtlas atlas(64, 64, 3, logger());
    const boost::shared_ptr<v3d::image::Image> sprite = painted(glm::uvec2(8, 6), 17);

    const glm::ivec4 region = atlas.region(8, 6);
    BOOST_REQUIRE(region.x >= 0);
    atlas.region(region, sprite->data(), 8 * 3);

    const boost::shared_ptr<v3d::image::Image> back =
        v3d::image::crop(*atlas.image(), region.x, region.y, 8, 6);
    BOOST_REQUIRE(back);
    BOOST_CHECK(v3d::image::compare(*back, *sprite, 0).match);
}

};  // namespace
