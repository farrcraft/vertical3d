/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Built.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Primitives.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/image/Image.h>
#include <api/image/reader/Png.h>
#include <api/material/Constant.h>
#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/material/Type.h>
#include <api/material/tests/Required.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/vulkan/frame/Capture.h>
#include <api/render/realtime/frame/Recorder.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/Look.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/ShadedPass.h>
#include <vertical3d/src/view/Shading.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/weight/Shown.h>
#include <vertical3d/tests/support/Deformers.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

using v3d::material::test::required;

namespace {

const VkFormat colourFormat = VK_FORMAT_R8G8B8A8_UNORM;
const uint32_t size = 64;
constexpr glm::vec4 background(0.0F, 0.0F, 0.0F, 1.0F);

/**
 * A perspective camera at z of -5 looking along +z at the origin, as the editor's views are
 * made: through a camera profile seen right-handed, so the case draws with the editor's own
 * conventions.
 **/
v3d::type::camera::Camera camera() {
    v3d::type::camera::Profile profile("view");
    profile.orthographic(false);
    profile.fov(60.0F);
    profile.eye(glm::vec3(0.0F, 0.0F, -5.0F));
    profile.lookat(glm::vec3(0.0F));
    profile.size(glm::uvec2(size, size));
    profile.pixelAspect(1.0F);
    v3d::type::camera::Camera result(v3d::editor::scene::item::rightHanded(profile));
    result.createProjection();
    result.createView();
    return result;
}

/**
 * One face of a cube, the one facing the camera, as a mesh of its own: its outside faces the
 * camera, and its back faces away.
 **/
boost::shared_ptr<v3d::brep::BRep> facing() {
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
    for (v3d::brep::Index face = 0; face < cube->faceCount(); face++) {
        if (cube->face(face)->normal().z < -0.5F) {
            std::vector<glm::vec3> points;
            for (const v3d::brep::Index edge : v3d::brep::faceLoop(*cube, face)) {
                points.push_back(cube->vertex(cube->edge(edge)->vertex())->point());
            }
            return v3d::brep::build::mesh(v3d::brep::build::Polygons::of({ points }), v3d::brep::build::Options{}).value().mesh;
        }
    }
    return nullptr;
}

/**
 * Draw a scene through the shaded pass into a fresh target, as a view of that display would,
 * and read back the pixel at the middle, or that many pixels to its right.
 * @param weights which weights the view shows, or null for none
 * @param evaluation what the view shows of the scene, or null for the scene's own
 **/
glm::vec4 middle(v3d::test::Headless* headless, v3d::editor::view::ShadedPass* shaded, const v3d::editor::scene::Scene& scene,
    const v3d::editor::view::ViewPort::Display& display, const std::string& name, std::size_t right = 0,
    const v3d::editor::view::weight::Shown* weights = nullptr, const v3d::editor::scene::evaluation::Evaluation* evaluation = nullptr) {
    using v3d::render::realtime::vulkan::frame::Capture;
    using v3d::render::realtime::frame::Recorder;
    using v3d::render::realtime::frame::RenderTarget;

    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless->context,
        RenderTarget::Spec{.width = size, .height = size, .colour = colourFormat, .depth = true});
    const v3d::type::camera::Camera view = camera();

    v3d::render::realtime::frame::Frame frame;
    const boost::shared_ptr<v3d::render::realtime::frame::Pass> pass = frame.pass("view");
    pass->clearColour(background);
    pass->depth(true);
    pass->camera(view.view(), view.projection());
    shaded->submit(scene, display, pass.get(), weights, evaluation);

    Capture capture(headless->device, headless->context->ring(), headless->logger);
    VkCommandBuffer commands = headless->context->ring()->begin();
    Recorder::Target described;
    described.image = target->image();
    described.view = target->view();
    described.extent = target->extent();
    described.depthImage = target->depthImage();
    described.depthView = target->depthView();
    described.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    Recorder::record(commands, frame, described, *headless->context->resources(), headless->context->frameUniforms().get());

    Capture::Source source;
    source.image = target->image();
    source.extent = target->extent();
    source.format = target->format();
    source.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    capture.record(commands, source);
    headless->submitAndWait(commands);
    BOOST_CHECK(headless->silent());
    shaded->collect();

    const std::string path = "data_out/" + name + ".png";
    BOOST_REQUIRE(capture.write(path));
    v3d::image::reader::Png png;
    const boost::shared_ptr<v3d::image::Image> picture = png.read(path).value_or(nullptr);
    BOOST_REQUIRE(picture != nullptr);
    const std::size_t centre = ((static_cast<std::size_t>(size / 2) * size) + (size / 2) + right) * 4;
    const unsigned char* texel = picture->data() + centre;
    return glm::vec4(texel[0], texel[1], texel[2], texel[3]) / 255.0F;
}

/**
 * The first face of a mesh whose normal points along a direction.
 **/
v3d::brep::Index facingAlong(const v3d::brep::BRep& mesh, const glm::vec3& direction) {
    for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
        if (glm::dot(mesh.face(face)->normal(), direction) > 0.5F) {
            return face;
        }
    }
    return v3d::brep::INVALID_ID;
}

bool lit(const glm::vec4& colour) {
    return glm::length(glm::vec3(colour)) > 0.1F;
}

BOOST_AUTO_TEST_SUITE(shaded_pass_test)

/**
 * A face whose outside faces the view is drawn when the back is culled and when nothing is,
 * and not when the front is culled. The case pins which winding the rasterizer counts as a
 * front face under the editor's camera.
 **/
BOOST_AUTO_TEST_CASE(a_face_toward_the_view_is_its_front) {
    v3d::test::Headless headless(colourFormat, size, size);
    v3d::editor::view::ShadedPass shaded(headless.context);
    v3d::editor::scene::Scene scene;
    scene.add(boost::make_shared<v3d::editor::scene::item::Mesh>(facing()));

    v3d::editor::view::ViewPort::Display display;
    display.cull = v3d::editor::view::ViewPort::Cull::Back;
    const glm::vec4 front = middle(&headless, &shaded, scene, display, "shaded_cull_back");
    BOOST_CHECK(lit(front));

    // lit head on by the light at the eye, so the surface comes out at its own colour
    BOOST_CHECK_CLOSE(front.r, v3d::editor::view::ShadedPass::surface.r, 2.0F);

    display.cull = v3d::editor::view::ViewPort::Cull::Front;
    BOOST_CHECK(!lit(middle(&headless, &shaded, scene, display, "shaded_cull_front")));

    display.cull = v3d::editor::view::ViewPort::Cull::None;
    BOOST_CHECK(lit(middle(&headless, &shaded, scene, display, "shaded_cull_none")));

    display.cull = v3d::editor::view::ViewPort::Cull::Both;
    BOOST_CHECK(!lit(middle(&headless, &shaded, scene, display, "shaded_cull_both")));
}

/**
 * Drawn as its edges or its corners, a face leaves its middle bare, where the device can draw
 * that way. Each fill and each shading draws without a validation message. The pixel read is a
 * little right of the middle, inside the face and off both of its diagonals, since an edge
 * that splits it may run through the middle itself.
 **/
BOOST_AUTO_TEST_CASE(every_fill_and_shading_draws_cleanly) {
    v3d::test::Headless headless(colourFormat, size, size);
    v3d::editor::view::ShadedPass shaded(headless.context);
    v3d::editor::scene::Scene scene;
    scene.add(boost::make_shared<v3d::editor::scene::item::Mesh>(facing()));

    for (const v3d::editor::view::Shading shading : { v3d::editor::view::Shading::Flat, v3d::editor::view::Shading::Smooth }) {
        for (const v3d::editor::view::ViewPort::Fill fill :
            { v3d::editor::view::ViewPort::Fill::Points, v3d::editor::view::ViewPort::Fill::Lines, v3d::editor::view::ViewPort::Fill::Fill }) {
            v3d::editor::view::ViewPort::Display display;
            display.shading = shading;
            display.cull = v3d::editor::view::ViewPort::Cull::None;
            display.front = fill;
            display.back = fill;
            const glm::vec4 centre = middle(&headless, &shaded, scene, display, "shaded_fill", 3);
            if (fill == v3d::editor::view::ViewPort::Fill::Fill || !shaded.nonSolid()) {
                BOOST_CHECK(lit(centre));
            } else {
                BOOST_CHECK(!lit(centre));
            }
        }
    }
}

/**
 * A mesh is uploaded once for each shading it is drawn in, again only when its geometry
 * changes, and let go of once nothing draws it.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_is_uploaded_again_only_when_it_changes) {
    v3d::test::Headless headless(colourFormat, size, size);
    v3d::editor::view::ShadedPass shaded(headless.context);
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> item = boost::make_shared<v3d::editor::scene::item::Mesh>(facing());
    scene.add(item);
    const v3d::editor::view::ViewPort::Display display;

    middle(&headless, &shaded, scene, display, "shaded_upload");
    middle(&headless, &shaded, scene, display, "shaded_upload");
    BOOST_CHECK_EQUAL(shaded.built(), 1U);

    // moving the item uploads nothing: its placement reaches the shader at each draw
    item->translation(glm::vec3(0.25F, 0.0F, 0.0F));
    middle(&headless, &shaded, scene, display, "shaded_upload");
    BOOST_CHECK_EQUAL(shaded.built(), 1U);

    // a change to the geometry does, and so does another shading
    item->geometry()->vertex(0)->point(item->geometry()->vertex(0)->point() * 1.1F);
    item->geometry()->touch();
    middle(&headless, &shaded, scene, display, "shaded_upload");
    BOOST_CHECK_EQUAL(shaded.built(), 2U);
    v3d::editor::view::ViewPort::Display flat;
    flat.shading = v3d::editor::view::Shading::Flat;
    middle(&headless, &shaded, scene, flat, "shaded_upload");
    BOOST_CHECK_EQUAL(shaded.built(), 3U);

    // a frame that draws none of them lets them all go
    BOOST_CHECK_EQUAL(shaded.uploaded(), 1U);
    shaded.collect();
    BOOST_CHECK_EQUAL(shaded.uploaded(), 0U);
}

/**
 * Smooth shading lights a mesh by the normals its flat and sharp attributes give. Here a cube's
 * face toward the view and one face beside it are smooth, and the rest flat. The light bends
 * across their shared edge, so the middle of the face toward the view is darker than the surface
 * colour. A sharp shared edge, or flat shading, lights the face by its own normal again.
 **/
BOOST_AUTO_TEST_CASE(smooth_shading_lights_by_the_stored_normals) {
    v3d::test::Headless headless(colourFormat, size, size);
    v3d::editor::view::ShadedPass shaded(headless.context);
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
    const v3d::brep::Index front = facingAlong(*cube, glm::vec3(0.0F, 0.0F, -1.0F));
    const v3d::brep::Index side = facingAlong(*cube, glm::vec3(1.0F, 0.0F, 0.0F));
    BOOST_REQUIRE(front != v3d::brep::INVALID_ID && side != v3d::brep::INVALID_ID);
    BOOST_REQUIRE(v3d::brep::setFlat(*cube, { front, side }, false).has_value());
    v3d::editor::scene::Scene scene;
    scene.add(boost::make_shared<v3d::editor::scene::item::Mesh>(cube));

    v3d::editor::view::ViewPort::Display display;
    display.shading = v3d::editor::view::Shading::Smooth;
    const glm::vec4 bent = middle(&headless, &shaded, scene, display, "shaded_stored_smooth");
    BOOST_CHECK(lit(bent));
    BOOST_CHECK_LT(bent.r, v3d::editor::view::ShadedPass::surface.r * 0.97F);

    display.shading = v3d::editor::view::Shading::Flat;
    const glm::vec4 faceted = middle(&headless, &shaded, scene, display, "shaded_stored_flat");
    BOOST_CHECK_CLOSE(faceted.r, v3d::editor::view::ShadedPass::surface.r, 2.0F);

    v3d::brep::Index shared = v3d::brep::INVALID_ID;
    for (const v3d::brep::Index half : v3d::brep::faceLoop(*cube, front)) {
        const v3d::brep::Index pair = cube->edge(half)->pair();
        if (pair != v3d::brep::INVALID_ID && cube->edge(pair)->face() == side) {
            shared = cube->edge(half)->fullEdge();
        }
    }
    BOOST_REQUIRE(shared != v3d::brep::INVALID_ID);
    BOOST_REQUIRE(v3d::brep::setSharp(*cube, { shared }, true).has_value());
    cube->touch();
    display.shading = v3d::editor::view::Shading::Smooth;
    const glm::vec4 split = middle(&headless, &shaded, scene, display, "shaded_stored_sharp");
    BOOST_CHECK_CLOSE(split.r, v3d::editor::view::ShadedPass::surface.r, 2.0F);
}

/**
 * A mesh with a colour attribute is drawn in its colours, lit as the surface colour is, and
 * without their alpha.
 **/
BOOST_AUTO_TEST_CASE(a_painted_mesh_is_drawn_in_its_colours) {
    v3d::test::Headless headless(colourFormat, size, size);
    v3d::editor::view::ShadedPass shaded(headless.context);
    const boost::shared_ptr<v3d::brep::BRep> face = facing();
    BOOST_REQUIRE(v3d::brep::setColor(*face, v3d::brep::Domain::Face, { 0 }, glm::vec4(0.8F, 0.2F, 0.1F, 0.25F)).has_value());
    v3d::editor::scene::Scene scene;
    scene.add(boost::make_shared<v3d::editor::scene::item::Mesh>(face));

    for (const v3d::editor::view::Shading shading : { v3d::editor::view::Shading::Flat, v3d::editor::view::Shading::Smooth }) {
        v3d::editor::view::ViewPort::Display display;
        display.shading = shading;
        const glm::vec4 painted = middle(&headless, &shaded, scene, display, "shaded_painted");
        BOOST_CHECK_CLOSE(painted.r, 0.8F, 2.0F);
        BOOST_CHECK_CLOSE(painted.g, 0.2F, 3.0F);
        BOOST_CHECK_CLOSE(painted.b, 0.1F, 5.0F);
        BOOST_CHECK_CLOSE(painted.a, 1.0F, 1.0F);
    }
}

/**
 * A face that wears a material is drawn in its base colour, over the mesh's own colours, and a face
 * whose slot has none keeps those colours. Changing the material uploads nothing.
 **/
BOOST_AUTO_TEST_CASE(a_face_is_drawn_in_its_materials_base_colour) {
    v3d::test::Headless headless(colourFormat, size, size);
    v3d::editor::view::ShadedPass shaded(headless.context);
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
    const v3d::brep::Index front = facingAlong(*cube, glm::vec3(0.0F, 0.0F, -1.0F));
    BOOST_REQUIRE(front != v3d::brep::INVALID_ID);
    BOOST_REQUIRE(v3d::brep::setColor(*cube, v3d::brep::Domain::Face, { front }, glm::vec4(0.1F, 0.2F, 0.8F, 1.0F)).has_value());
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> item = boost::make_shared<v3d::editor::scene::item::Mesh>(cube);
    scene.add(item);
    v3d::material::Material paint = v3d::material::Material::make("Paint");
    // a linear half, which the display shows at 0.735
    required(paint.surface).inputs.emplace("base_color", v3d::material::Constant{ .type = v3d::material::Type::Color3,
        .value = glm::vec3(0.5F, 0.0F, 1.0F), .colourSpace = "lin_rec709_scene" });
    required(paint.surface).inputs.emplace("base_weight", v3d::material::Constant{ .type = v3d::material::Type::Float, .value = 1.0F });
    BOOST_REQUIRE(scene.add(paint));

    const boost::shared_ptr<v3d::editor::scene::Scene> held(&scene, [](v3d::editor::scene::Scene*) {});
    const v3d::editor::command::Look::Made all = v3d::editor::command::Look::assign(held, { item }, paint.id);
    BOOST_REQUIRE(all.has_value());
    (*all)->redo();
    const v3d::editor::view::ViewPort::Display display;
    const glm::vec4 worn = middle(&headless, &shaded, scene, display, "shaded_material");
    BOOST_CHECK_CLOSE(worn.r, 0.735F, 2.0F);
    BOOST_CHECK_SMALL(worn.g, 0.01F);
    BOOST_CHECK_CLOSE(worn.b, 1.0F, 2.0F);

    // a weight of zero makes the material black
    const std::size_t built = shaded.built();
    required(paint.surface).inputs["base_weight"] = v3d::material::Constant{ .type = v3d::material::Type::Float, .value = 0.0F };
    BOOST_REQUIRE(scene.replace(paint));
    BOOST_CHECK(!lit(middle(&headless, &shaded, scene, display, "shaded_material_black")));
    BOOST_CHECK_EQUAL(shaded.built(), built);

    // the front alone takes no material, and shows the colour painted on it
    item->selected(true);
    scene.components().select(item->id(), v3d::editor::scene::item::Component::Face, front, true);
    const v3d::editor::command::Look::Made bare = v3d::editor::command::Look::assignFaces(held, v3d::material::Id());
    BOOST_REQUIRE(bare.has_value());
    (*bare)->redo();
    BOOST_REQUIRE(item->worn(front).nil());
    const glm::vec4 own = middle(&headless, &shaded, scene, display, "shaded_material_bare");
    BOOST_CHECK_CLOSE(own.r, 0.1F, 5.0F);
    BOOST_CHECK_CLOSE(own.b, 0.8F, 2.0F);
}

/**
 * A deformed mesh is drawn where its deformers put it, from an upload of its own. A frame that
 * moves none of its points uploads nothing, and one that does uploads it alone.
 **/
BOOST_AUTO_TEST_CASE(a_deformed_mesh_is_drawn_as_its_shape) {
    v3d::test::Headless headless(colourFormat, size, size);
    v3d::editor::view::ShadedPass shaded(headless.context);
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> bent = boost::make_shared<v3d::editor::scene::item::Mesh>(facing());
    scene.add(bent);
    BOOST_REQUIRE(scene.deformers(bent->id(), v3d::editor::test::offset(7, 0.0F)));
    v3d::animation::Curve slide;
    slide.set(1.0F, 0.0F);
    slide.set(2.0F, 8.0F);
    BOOST_REQUIRE(scene.curve(bent->id(), v3d::editor::scene::deform::Stack::path(7, "x"), slide));
    const v3d::editor::view::ViewPort::Display display;

    scene.frame(1);
    BOOST_CHECK(lit(middle(&headless, &shaded, scene, display, "shaded_deformed_held")));
    scene.frame(2);
    BOOST_CHECK(!lit(middle(&headless, &shaded, scene, display, "shaded_deformed_moved")));
    BOOST_CHECK_EQUAL(shaded.built(), 2U);
    BOOST_CHECK_EQUAL(shaded.uploaded(), 1U);
    scene.frame(3);
    middle(&headless, &shaded, scene, display, "shaded_deformed_moved");
    BOOST_CHECK_EQUAL(shaded.built(), 2U);

    // two more items show the same geometry as it is held, and share one upload
    scene.add(boost::make_shared<v3d::editor::scene::item::Mesh>(bent->geometry()));
    scene.add(boost::make_shared<v3d::editor::scene::item::Mesh>(bent->geometry()));
    BOOST_CHECK(lit(middle(&headless, &shaded, scene, display, "shaded_deformed_beside")));
    BOOST_CHECK_EQUAL(shaded.built(), 3U);
    BOOST_CHECK_EQUAL(shaded.uploaded(), 2U);
}

/**
 * A pass draws the shapes of the evaluation it is given. One view that shows a mesh as a game does
 * and one that shows the editor's shape each keep an upload, and neither builds the other's again.
 **/
BOOST_AUTO_TEST_CASE(a_game_shape_has_an_upload_of_its_own) {
    v3d::test::Headless headless(colourFormat, size, size);
    v3d::editor::view::ShadedPass shaded(headless.context);
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> bent = boost::make_shared<v3d::editor::scene::item::Mesh>(facing());
    scene.add(bent);
    BOOST_REQUIRE(scene.deformers(bent->id(), v3d::editor::test::offset(7, 8.0F)));
    const v3d::editor::view::ViewPort::Display display;
    v3d::editor::scene::evaluation::Evaluation game = scene.evaluate();
    // the same revision as the editor's shape, so only the source tells the two apart
    game.shape(bent->id(), { .geometry = bent->geometry(), .source = { .geometry = bent->geometry(), .item = bent->id(), .game = true },
        .revision = game.shape(*bent).revision });

    v3d::render::realtime::frame::Frame frame;
    const boost::shared_ptr<v3d::render::realtime::frame::Pass> pass = frame.pass("beside");
    for (int each = 0; each < 3; each++) {
        shaded.submit(scene, display, pass.get(), nullptr, &game);
        BOOST_CHECK(!lit(middle(&headless, &shaded, scene, display, "shaded_editor_shape")));
        shaded.submit(scene, display, pass.get());
        BOOST_CHECK(lit(middle(&headless, &shaded, scene, display, "shaded_game_shape", 0, nullptr, &game)));
    }
    BOOST_CHECK_EQUAL(shaded.built(), 2U);
    BOOST_CHECK_EQUAL(shaded.uploaded(), 2U);
}

/**
 * A view that shows weights draws a mesh by its weights in the chosen group, from blue at 0 through
 * green to red at 1, in place of its own colours. A face whose weights run from 0 to 1 is the green
 * of a half at its middle, and not a blend of blue and red. A change of weight shows, even when a
 * deformer that moves nothing stands between.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_is_drawn_in_the_colours_of_its_weights) {
    v3d::test::Headless headless(colourFormat, size, size);
    v3d::editor::view::ShadedPass shaded(headless.context);
    const boost::shared_ptr<v3d::brep::BRep> face = facing();
    BOOST_REQUIRE(v3d::brep::setColor(*face, v3d::brep::Domain::Face, { 0 }, glm::vec4(0.8F, 0.2F, 0.8F, 1.0F)).has_value());
    for (const char* const name : { "arm", "hand" }) {
        BOOST_REQUIRE(v3d::brep::weight::addGroup(*face, name).has_value());
    }
    std::vector<v3d::brep::Index> every;
    std::vector<v3d::brep::Index> left;
    for (v3d::brep::Index vertex = 0; vertex < face->vertexCount(); vertex++) {
        every.push_back(vertex);
        if (face->vertex(vertex)->point().x < 0.0F) {
            left.push_back(vertex);
        }
    }
    BOOST_REQUIRE(v3d::brep::weight::set(*face, every, 0, 1.0F, {}).has_value());
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> item = boost::make_shared<v3d::editor::scene::item::Mesh>(face);
    scene.add(item);
    const v3d::editor::view::weight::Shown arm{ .group = "arm" };
    const v3d::editor::view::weight::Shown hand{ .group = "hand" };

    for (const v3d::editor::view::Shading shading : { v3d::editor::view::Shading::Flat, v3d::editor::view::Shading::Smooth }) {
        v3d::editor::view::ViewPort::Display display;
        display.shading = shading;
        const glm::vec4 one = middle(&headless, &shaded, scene, display, "shaded_weight_one", 0, &arm);
        BOOST_CHECK(one.r > 0.8F && one.g < 0.2F && one.b < 0.2F);
        const glm::vec4 none = middle(&headless, &shaded, scene, display, "shaded_weight_none", 0, &hand);
        BOOST_CHECK(none.b > 0.7F && none.r < 0.2F && none.g < 0.3F);
    }

    const v3d::editor::view::ViewPort::Display display;
    BOOST_REQUIRE(scene.deformers(item->id(), v3d::editor::test::offset(7, 0.0F)));
    middle(&headless, &shaded, scene, display, "shaded_weight_deformed", 0, &hand);
    BOOST_REQUIRE(v3d::brep::weight::set(*face, left, 1, 1.0F, {}).has_value());
    const glm::vec4 half = middle(&headless, &shaded, scene, display, "shaded_weight_half", 0, &hand);
    BOOST_CHECK(half.g > 0.6F && half.r < 0.4F && half.b < 0.4F);
}

/**
 * A mesh is drawn in its own colours, to the last bit, where a view shows no weights, and where it
 * has no group for the view to show. It is, too, after the same mesh was drawn by its weights.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_with_no_weights_shown_keeps_its_colours) {
    v3d::test::Headless headless(colourFormat, size, size);
    v3d::editor::view::ShadedPass shaded(headless.context);
    const v3d::editor::view::weight::Shown shown{ .group = "arm" };
    const v3d::editor::view::ViewPort::Display display;
    for (const bool painted : { false, true }) {
        const boost::shared_ptr<v3d::brep::BRep> face = facing();
        if (painted) {
            BOOST_REQUIRE(v3d::brep::setColor(*face, v3d::brep::Domain::Face, { 0 }, glm::vec4(0.8F, 0.2F, 0.4F, 0.0F)).has_value());
        }
        v3d::editor::scene::Scene scene;
        scene.add(boost::make_shared<v3d::editor::scene::item::Mesh>(face));
        const glm::vec4 colour = painted ? glm::vec4(0.8F, 0.2F, 0.4F, 1.0F) : v3d::editor::view::ShadedPass::surface;
        const glm::vec4 expected = glm::vec4(glm::ivec4(colour * 255.0F + 0.5F)) / 255.0F;
        BOOST_CHECK(middle(&headless, &shaded, scene, display, "shaded_weightless") == expected);
        BOOST_CHECK(middle(&headless, &shaded, scene, display, "shaded_weightless", 0, &shown) == expected);

        BOOST_REQUIRE(v3d::brep::weight::addGroup(*face, "arm").has_value());
        BOOST_CHECK(middle(&headless, &shaded, scene, display, "shaded_weightless", 0, &shown) != expected);
        BOOST_CHECK(middle(&headless, &shaded, scene, display, "shaded_weightless") == expected);
    }
}

/**
 * The colours a view draws change under the brush as a stroke is drawn, and go back when it is
 * undone. The weights are not kept whole, since a point in one group would then be wholly in it. A
 * view that is not told to show weights shows them while the brush is on.
 **/
BOOST_AUTO_TEST_CASE(a_stroke_changes_the_colours_a_view_draws) {
    using v3d::brep::weight::brush::Brush;
    using v3d::editor::view::ViewPort;
    v3d::test::Headless headless(colourFormat, size, size);
    v3d::editor::view::ShadedPass shaded(headless.context);
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> item = boost::make_shared<v3d::editor::scene::item::Mesh>(facing());
    BOOST_REQUIRE(v3d::brep::weight::addGroup(*item->geometry(), "arm").has_value());
    scene->add(item);
    item->selected(true);
    const boost::shared_ptr<ViewPort> view = boost::make_shared<ViewPort>("view", camera().profile());
    view->resize(glm::vec4(0.0F, 0.0F, size, size));
    const boost::shared_ptr<v3d::editor::view::weight::Shown> shown = boost::make_shared<v3d::editor::view::weight::Shown>();
    const boost::shared_ptr<v3d::editor::command::Stack> history = boost::make_shared<v3d::editor::command::Stack>();
    v3d::editor::tool::WeightBrush brush({ .scene = scene, .commands = history, .shown = shown, .refuse = [](const std::string& reason) { BOOST_ERROR(reason); } });
    brush.view(view);
    brush.painting({ .brush = { .kind = Brush::Kind::Add, .falloff = Brush::Falloff::Constant, .radius = 4.0F, .strength = 0.5F }, .whole = false });
    const auto drawn = [&](const std::string& name) {
        return middle(&headless, &shaded, *scene, view->display(), name, 0, shown->in(*view) ? shown.get() : nullptr);
    };

    const glm::vec4 own = drawn("shaded_brush_off");
    BOOST_CHECK(own != glm::vec4(0.0F, 0.0F, 0.0F, 1.0F));
    brush.on(true);
    const glm::vec4 none = drawn("shaded_brush_none");
    BOOST_CHECK(none.b > 0.7F && none.r < 0.2F && none.g < 0.3F);
    const glm::vec2 centre(static_cast<float>(size) / 2.0F);
    brush.button(1, true, centre);
    brush.update();
    const glm::vec4 half = drawn("shaded_brush_half");
    BOOST_CHECK(half.g > 0.6F && half.r < 0.4F && half.b < 0.4F);
    brush.button(1, false, centre);
    BOOST_CHECK(drawn("shaded_brush_half") == half);
    BOOST_REQUIRE(history->undo());
    BOOST_CHECK(drawn("shaded_brush_none") == none);
    brush.on(false);
    BOOST_CHECK(drawn("shaded_brush_off") == own);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
