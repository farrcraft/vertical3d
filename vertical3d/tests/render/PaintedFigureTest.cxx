/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/colour/Transform.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/render/Delegate.h>
#include <vertical3d/src/render/MoyaDelegate.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/tests/support/figure/Painted.h>

#include <chrono>
#include <cmath>
#include <cstddef>
#include <expected>
#include <string>
#include <thread>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace render = v3d::editor::render;
using v3d::editor::test::Painted;

/**
 * Put an sRGB picture through the view a render's picture is shown in, which maps its tones.
 **/
void show(v3d::image::Image* picture) {
    const v3d::colour::Config config;
    const std::string display = config.defaultDisplay();
    const std::expected<v3d::colour::Transform, v3d::type::Failure> from = config.input("srgb_rec709_scene");
    const std::expected<v3d::colour::Transform, v3d::type::Failure> to = config.display(display, config.defaultView(display));
    BOOST_REQUIRE(from.has_value() && to.has_value());
    const std::size_t bytes = static_cast<std::size_t>(picture->width()) * picture->height() * 3U;
    for (std::size_t at = 0; at < bytes; at += 3) {
        unsigned char* const pixel = picture->data() + at;
        const glm::vec3 shown = glm::clamp(to->apply(from->apply(glm::vec3(pixel[0], pixel[1], pixel[2]) / 255.0F)), 0.0F, 1.0F);
        for (int channel = 0; channel < 3; channel++) {
            pixel[channel] = static_cast<unsigned char>(std::lround(shown[channel] * 255.0F));
        }
    }
}

/**
 * Hold moya's render of a figure made from a file to the file's merged picture.
 * @param colours how many colours the merged picture has
 **/
void held(const std::string& file, std::size_t colours) {
    const Painted painted(file);
    v3d::editor::scene::RenderSettings settings;
    settings.size = glm::uvec2(Painted::SIZE, Painted::SIZE);
    settings.samples = 8;
    render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>(),
        [held = painted.figures](const std::string& path) { return held->images().picture(path); });
    delegate.render(*painted.document->scene(), Painted::view(), settings);
    constexpr std::chrono::milliseconds pause{ 10 };
    constexpr int tries = 6000;
    for (int attempt = 0; attempt < tries && delegate.status().state == render::Delegate::State::Rendering; attempt++) {
        std::this_thread::sleep_for(pause);
    }
    BOOST_REQUIRE(delegate.status().state == render::Delegate::State::Finished);
    const boost::shared_ptr<v3d::image::Image> picture = delegate.picture(render::Delegate::Channel::Beauty);
    BOOST_REQUIRE(picture);
    show(painted.merged.get());
    painted.areasHeld(colours, *picture, 4.0);
    BOOST_CHECK(painted.reports.empty());
}

BOOST_AUTO_TEST_SUITE(painted_figure_render_test)

/**
 * moya's render of a figure made from a PSD is the file's merged picture, as the render's view
 * shows it. moya blends linear light, so a part that is half clear differs a little.
 **/
BOOST_AUTO_TEST_CASE(a_render_of_a_painted_figure_is_its_merged_picture) {
    // three of the background, and those of the torso, the glow, the spark and the arm
    held("painted.psd", 7);
}

/**
 * The render is the merged picture for a file with tags too. The figure wears the skin the file
 * shows, and the coat is a traced mesh.
 **/
BOOST_AUTO_TEST_CASE(a_render_of_a_tagged_figure_is_its_merged_picture) {
    // three of the background, four of the coat, and those of the shirt, the hat and the mouth
    held("tagged.psd", 10);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
