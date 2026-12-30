/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/asset/Writer.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::test {

/**
 * Write a black PNG image of a size, making the directory it is in.
 **/
inline void picture(const boost::filesystem::path& file, const glm::uvec2& size) {
    boost::filesystem::create_directories(file.parent_path());
    const v3d::image::Encoded bytes = v3d::image::Factory().encode(
        boost::make_shared<v3d::image::Image>(size, v3d::image::Image::Format::RGB, v3d::image::Image::ChannelType::Integer8), "png");
    BOOST_REQUIRE(bytes.has_value());
    BOOST_REQUIRE(v3d::asset::writeFile(file, *bytes).has_value());
}

};  // namespace v3d::editor::test
