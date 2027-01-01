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
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/view/figure/Pass.h>
#include <vertical3d/tests/support/figure/Arm.h>

#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::test::Arm;
using v3d::render::realtime::frame::RenderTarget;

BOOST_AUTO_TEST_SUITE(arm_picture_test)

/**
 * A view of the example's arm shows nothing through the seam of its two meshes on any frame. The
 * arm is one piece with no hole.
 **/
BOOST_AUTO_TEST_CASE(a_view_of_the_arm_has_no_gap) {
    constexpr VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;
    const Arm made;
    v3d::test::Headless headless(format, Arm::SIZE, Arm::SIZE);
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    v3d::type::camera::Camera camera(v3d::editor::scene::item::rightHanded(Arm::view()));
    camera.createProjection();
    camera.createView();
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{ .width = Arm::SIZE, .height = Arm::SIZE, .colour = format, .depth = true });
    for (int frame = Arm::FIRST; frame <= Arm::LAST; frame++) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            made.document->scene()->frame(frame);
            v3d::render::realtime::frame::Frame drawn;
            const boost::shared_ptr<v3d::render::realtime::frame::Pass> pass = drawn.pass("view");
            pass->target(target);
            pass->clearColour(glm::vec4(1.0F));
            pass->depth(true);
            pass->camera(camera.view(), camera.projection());
            parts.submit(made.figures.get(), *made.document->scene(), camera, pass.get());
            const boost::shared_ptr<v3d::image::Image> picture = headless.picture(drawn, *target, "data_out/arm_" + std::to_string(frame) + ".png");
            BOOST_REQUIRE(picture);
            BOOST_CHECK(headless.silent());
            made.whole(*picture, camera, Arm::halves());
            made.closed(*picture, camera);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
