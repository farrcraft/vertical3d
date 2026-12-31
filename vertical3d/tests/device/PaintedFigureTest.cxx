/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Image.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/type/camera/Camera.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/view/figure/Pass.h>
#include <vertical3d/tests/support/figure/Painted.h>

#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::test::Painted;
using v3d::render::realtime::frame::RenderTarget;

const VkFormat colourFormat = VK_FORMAT_R8G8B8A8_UNORM;

/**
 * Hold a view of a figure made from a file to the file's merged picture.
 * @param after the file as it is once it is painted over, or empty to leave it as it is
 **/
void held(const std::string& file, const std::string& after = "") {
    v3d::test::Headless headless(colourFormat, Painted::SIZE, Painted::SIZE);
    Painted painted(file);
    if (!after.empty()) {
        painted.repaint(after);
    }
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{ .width = Painted::SIZE, .height = Painted::SIZE, .colour = colourFormat, .depth = true });
    v3d::type::camera::Camera camera(v3d::editor::scene::item::rightHanded(Painted::view()));
    camera.createProjection();
    camera.createView();
    v3d::render::realtime::frame::Frame frame;
    const boost::shared_ptr<v3d::render::realtime::frame::Pass> pass = frame.pass("view");
    pass->target(target);
    pass->clearColour(glm::vec4(0.0F, 0.0F, 0.0F, 1.0F));
    pass->depth(true);
    pass->camera(camera.view(), camera.projection());
    parts.submit(painted.figures.get(), *painted.document->scene(), camera, pass.get());
    const boost::shared_ptr<v3d::image::Image> picture = headless.picture(frame, *target, "data_out/figure_" + (after.empty() ? file : after) + ".png");
    BOOST_REQUIRE(picture);
    painted.held(*picture, 2);
    BOOST_CHECK(headless.silent());
    BOOST_CHECK(painted.reports.empty());
}

BOOST_AUTO_TEST_SUITE(painted_figure_test)

/**
 * A view of a figure made from a PSD is the file's merged picture, at every pixel. A view blends
 * the values an image stores, as Photoshop does, so only the rounding of each blend differs.
 **/
BOOST_AUTO_TEST_CASE(a_view_of_a_painted_figure_is_its_merged_picture) {
    held("painted.psd");
}

/**
 * The view is the merged picture for a file with tags too, one of whose layers is a traced mesh.
 **/
BOOST_AUTO_TEST_CASE(a_view_of_a_tagged_figure_is_its_merged_picture) {
    held("tagged.psd");
}

/**
 * The view is the merged picture of a file that was painted over and read again. The torso grew,
 * the glow lost its top, and the scarf is new.
 **/
BOOST_AUTO_TEST_CASE(a_view_of_a_figure_read_again_is_its_merged_picture) {
    held("painted.psd", "repainted.psd");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
