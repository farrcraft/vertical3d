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
#include <vertical3d/tests/support/figure/Sleeve.h>

#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::test::Sleeve;
using v3d::render::realtime::frame::RenderTarget;

BOOST_AUTO_TEST_SUITE(sleeve_picture_test)

/**
 * A view of each sleeve of the example, bent, has no gap along the outline of its paint.
 **/
BOOST_AUTO_TEST_CASE(a_view_of_a_bent_sleeve_has_no_gap) {
    constexpr VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;
    const Sleeve made;
    v3d::test::Headless headless(format, Sleeve::SIZE, Sleeve::SIZE);
    v3d::editor::view::figure::Pass parts(headless.context, [](const std::string& message) { BOOST_ERROR(message); });
    v3d::type::camera::Camera camera(v3d::editor::scene::item::rightHanded(Sleeve::view()));
    camera.createProjection();
    camera.createView();
    for (const Sleeve::Skin skin : { Sleeve::Skin::Traced, Sleeve::Skin::Linked }) {
        const std::string name = std::to_string(static_cast<int>(skin));
        BOOST_TEST_CONTEXT("skin " << name) {
            made.stand(Sleeve::BENT, skin);
            const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless.context,
                RenderTarget::Spec{ .width = Sleeve::SIZE, .height = Sleeve::SIZE, .colour = format, .depth = true });
            v3d::render::realtime::frame::Frame frame;
            const boost::shared_ptr<v3d::render::realtime::frame::Pass> pass = frame.pass("view");
            pass->target(target);
            pass->clearColour(glm::vec4(1.0F));
            pass->depth(true);
            pass->camera(camera.view(), camera.projection());
            parts.submit(made.figures.get(), *made.document->scene(), camera, pass.get());
            const boost::shared_ptr<v3d::image::Image> picture = headless.picture(frame, *target, "data_out/sleeve_" + name + ".png");
            BOOST_REQUIRE(picture);
            BOOST_CHECK(headless.silent());
            made.whole(*picture, camera, { "sleeve" });
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
