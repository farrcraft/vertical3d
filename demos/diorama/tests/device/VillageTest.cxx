/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Manager.h>
#include <api/asset/media/Loaders.h>
#include <api/image/Image.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/type/camera/Isometric.h>
#include <demos/diorama/src/Layout.h>
#include <demos/diorama/src/Village.h>

#include <vulkan/vulkan.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/smart_ptr/weak_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <entt/entt.hpp>

using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::RenderTarget;

namespace {

/** The format of the window's colour pass, unless an app asks for another. **/
const VkFormat outputFormat = VK_FORMAT_R8G8B8A8_UNORM;

const uint32_t width = 1280;
const uint32_t height = 720;

using Picture = boost::shared_ptr<v3d::image::Image>;

/**
 * The whole village under the camera the diorama starts with, drawn into a target in place of a
 * window. Declare it after the Headless it draws with.
 **/
class Stage final {
 public:
    explicit Stage(v3d::test::Headless* headless) :
        headless_(headless),
        assets_(boost::make_shared<v3d::asset::Manager>("data/", headless->logger)),
        output_(boost::make_shared<RenderTarget>(*headless->context,
            RenderTarget::Spec{.width = width, .height = height, .colour = outputFormat})) {
        v3d::asset::media::registerLoaders(*assets_, headless->logger);
        village_ = boost::make_shared<diorama::Village>(headless->logger, headless->context, assets_);
        BOOST_REQUIRE(village_->place(&registry_, diorama::layout()).has_value());
        village_->resize(width, height);
        moment_.orbit.start(v3d::type::camera::Isometric::DIAGONAL_START);
        moment_.orbit.zoom(8.0F);
        moment_.light = diorama::sunlight(0.0F);
    }

    /** Draw a frame shown one way, in the frame the last one was drawn in, and read it back. **/
    Picture draw(const diorama::Village::Display& display, const std::string& path) {
        village_->show(&frame_, display);
        const boost::shared_ptr<Pass> into = frame_.pass("colour");
        into->target(output_);
        village_->draw(&frame_, into.get(), moment_, registry_);
        const Picture picture = headless_->picture(frame_, *output_, path);
        frame_.reset();
        BOOST_REQUIRE(picture);
        BOOST_TEST(!village_->refused().has_value());
        return picture;
    }

    diorama::Village& village() noexcept {
        return *village_;
    }

    Frame& frame() noexcept {
        return frame_;
    }

 private:
    v3d::test::Headless* headless_;
    boost::shared_ptr<v3d::asset::Manager> assets_;
    boost::shared_ptr<RenderTarget> output_;
    boost::shared_ptr<diorama::Village> village_;
    entt::registry registry_;
    diorama::Village::Moment moment_;
    Frame frame_;
};

/** The average of a picture's channels, from 0 to 255. **/
double average(const v3d::image::Image& picture) {
    const std::size_t texels = static_cast<std::size_t>(picture.width()) * picture.height();
    double sum = 0.0;
    for (std::size_t texel = 0; texel < texels; texel++) {
        const unsigned char* at = picture.data() + (texel * 4);
        sum += (at[0] + at[1] + at[2]) / 3.0;
    }
    return sum / static_cast<double>(texels);
}

bool same(const v3d::image::Image& one, const v3d::image::Image& other) {
    return std::equal(one.data(), one.data() + one.size(), other.data(), other.data() + other.size());
}

/**
 * The village is drawn into an sRGB scene unless it is asked for a float one. A float scene is
 * brighter at a higher exposure, and an sRGB one is the same at any. The sRGB picture drawn after
 * a float one is the first one again.
 *
 * The pictures are written to data_out/village_*.png, for a person to look at.
 **/
BOOST_AUTO_TEST_CASE(the_village_is_drawn_into_an_srgb_scene_and_into_a_float_one) {
    v3d::test::Headless headless(outputFormat, width, height);
    Stage stage(&headless);

    const Picture plain = stage.draw({}, "data_out/village_srgb.png");
    BOOST_TEST(stage.village().format() == VK_FORMAT_R8G8B8A8_SRGB);

    const Picture level = stage.draw({ .floating = true }, "data_out/village_float.png");
    BOOST_TEST(stage.village().format() == VK_FORMAT_R16G16B16A16_SFLOAT);
    const Picture raised = stage.draw({ .floating = true, .exposure = 1.0F }, "data_out/village_float_raised.png");
    const Picture lowered = stage.draw({ .floating = true, .exposure = -1.0F }, "data_out/village_float_lowered.png");
    BOOST_TEST_MESSAGE("average " << average(*plain) << " in sRGB, " << average(*lowered) << ", " << average(*level) << " and "
        << average(*raised) << " in float");
    BOOST_TEST(average(*lowered) + 10.0 < average(*level));
    BOOST_TEST(average(*level) + 10.0 < average(*raised));

    const Picture again = stage.draw({ .floating = false, .exposure = 1.0F }, "data_out/village_srgb_again.png");
    BOOST_TEST(stage.village().format() == VK_FORMAT_R8G8B8A8_SRGB);
    BOOST_TEST(same(*plain, *again));
    BOOST_TEST(headless.silent());
}

/**
 * A scene that replaced another leaves no pass that reads the old target, so the old target does
 * not stay in memory. A change of exposure alone keeps the scene.
 **/
BOOST_AUTO_TEST_CASE(a_replaced_scene_is_read_by_no_pass) {
    v3d::test::Headless headless(outputFormat, width, height);
    Stage stage(&headless);
    stage.draw({}, "data_out/village_replaced.png");
    const boost::weak_ptr<RenderTarget> old = stage.frame().pass("lit")->target();

    stage.draw({ .floating = true }, "data_out/village_replaced.png");
    BOOST_TEST(old.expired());
    BOOST_TEST(stage.frame().pass("colour")->reads().size() == 1U);

    const boost::shared_ptr<RenderTarget> kept = stage.frame().pass("lit")->target();
    stage.draw({ .floating = true, .exposure = 2.0F }, "data_out/village_replaced.png");
    BOOST_TEST((stage.frame().pass("lit")->target() == kept));
    BOOST_TEST(headless.silent());
}

};  // namespace
