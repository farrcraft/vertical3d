/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Primitives.h>
#include <api/curve/CatmullRom.h>
#include <api/curve/Curves.h>
#include <api/curve/Poly.h>
#include <api/log/Logger.h>
#include <api/type/camera/Profile.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Change.h>
#include <moya/libmoya/scene/Description.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <vertical3d/src/render/MoyaDelegate.h>
#include <vertical3d/src/render/RIBExportVisitor.h>
#include <vertical3d/src/render/SceneTranslator.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace moya = v3d::moya::scene;
namespace scene = v3d::editor::scene;
typedef v3d::editor::render::RIBExportVisitor::Output Output;

/** Two mesh items that show one cube, the second three units along x. **/
struct Shared {
    Shared() :
        left(boost::make_shared<scene::item::Mesh>(v3d::brep::cube())),
        right(boost::make_shared<scene::item::Mesh>(left->geometry())) {
        left->name("Left");
        right->name("Right");
        right->translation(glm::vec3(3.0F, 0.0F, 0.0F));
        editor.add(left);
        editor.add(right);
    }

    scene::Scene editor;
    boost::shared_ptr<scene::item::Mesh> left;
    boost::shared_ptr<scene::item::Mesh> right;
};

/** The camera every case renders from. **/
v3d::type::camera::Profile view() {
    v3d::type::camera::Profile profile("shot");
    profile.fov(50.0F);
    profile.clipping(glm::vec2(0.5F, 250.0F));
    profile.eye(glm::vec3(0.0F, 0.0F, -8.0F));
    return profile;
}

/** A small picture, at two samples along each axis. **/
Output output() {
    Output made;
    made.settings.size = glm::uvec2(64, 48);
    made.settings.samples = 2;
    return made;
}

/** The scene the translator makes of an editor's scene. **/
std::string translated(const scene::Scene& editor, const Output& settings = output()) {
    moya::Scene made(moya::kinds());
    v3d::editor::render::SceneTranslator translator(&made);
    translator.update(editor, editor.evaluate(), view(), settings);
    made.apply();
    return moya::describe(made);
}

/** The scene the RIB export makes of an editor's scene through moya's RIB client. **/
std::string exported(const scene::Scene& editor, const Output& settings = output()) {
    moya::Scene made(moya::kinds());
    v3d::moya::ri::SceneClient client(made, boost::make_shared<v3d::log::Logger>());
    client.frame([&made]() { made.apply(); });
    BOOST_REQUIRE(v3d::editor::render::shoot(&client, editor, editor.evaluate(), view(), settings).has_value());
    return moya::describe(made);
}

/** What happened to each object after a version, as kind, name and what changed. **/
std::vector<std::string> changes(const moya::Scene& made, std::uint64_t since) {
    std::vector<std::string> found;
    for (const moya::Change& change : made.changes(since)) {
        std::string line = made.schema().kind(change.handle.kind).name;
        switch (change.what) {
            case moya::Change::What::Created: line += " created"; break;
            case moya::Change::What::Modified: line += " modified"; break;
            case moya::Change::What::Removed: line += " removed"; break;
        }
        for (const std::string& parameter : change.parameters) {
            line += " " + parameter;
        }
        found.push_back(line);
    }
    return found;
}

BOOST_AUTO_TEST_CASE(translator_a_mesh_alone_describes_as_the_rib_export_does_test) {
    scene::Scene editor;
    editor.add(boost::make_shared<scene::item::Mesh>(v3d::brep::cube()));
    const std::string direct = translated(editor);
    BOOST_TEST(direct == exported(editor));
    BOOST_TEST(direct.find("distantLight \"camera light\"") != std::string::npos);

    // the options name the device the settings ask for, as the export does
    Output gpu = output();
    gpu.settings.device = scene::RenderSettings::Device::Gpu;
    const std::string onGpu = translated(editor, gpu);
    BOOST_TEST(onGpu == exported(editor, gpu));
    BOOST_TEST(onGpu != direct);
}

BOOST_AUTO_TEST_CASE(translator_a_scene_of_every_kind_describes_as_the_rib_export_does_test) {
    scene::Scene editor;
    const boost::shared_ptr<scene::item::Group> outer = boost::make_shared<scene::item::Group>();
    const boost::shared_ptr<scene::item::Mesh> held = boost::make_shared<scene::item::Mesh>(v3d::brep::plane());
    const boost::shared_ptr<scene::item::Mesh> inner = boost::make_shared<scene::item::Mesh>(v3d::brep::cube());
    outer->translation(glm::vec3(0.0F, 10.0F, 0.0F));
    held->translation(glm::vec3(2.0F, 0.0F, 0.0F));
    inner->translation(glm::vec3(0.0F, 0.0F, 3.0F));
    editor.add(outer);
    editor.add(held);
    editor.add(inner);
    editor.parent(held->id(), outer->id());
    editor.parent(inner->id(), held->id());

    for (const scene::item::Light::Type type : { scene::item::Light::Type::Point, scene::item::Light::Type::Distant, scene::item::Light::Type::Spot }) {
        const boost::shared_ptr<scene::item::Light> light = boost::make_shared<scene::item::Light>();
        scene::item::Light::Emission emission;
        emission.type = type;
        emission.intensity = 2.0F;
        emission.colour = glm::vec3(1.0F, 0.5F, 0.25F);
        light->emission(emission);
        light->translation(glm::vec3(1.0F, 2.0F, 3.0F));
        editor.add(light);
        editor.parent(light->id(), outer->id());
    }

    // two Catmull-Rom curves make one run, and a closed poly curve after them another
    const boost::shared_ptr<v3d::curve::Curves> curves = boost::make_shared<v3d::curve::Curves>();
    const std::vector<glm::vec3> points{ { 0, 0, 0 }, { 1, 1, 0 }, { 2, 0, 0 } };
    BOOST_REQUIRE(curves->add({ .shape = v3d::curve::CatmullRom{ points } }).has_value());
    BOOST_REQUIRE(curves->add({ .shape = v3d::curve::CatmullRom{ points } }).has_value());
    BOOST_REQUIRE(curves->add({ .shape = v3d::curve::Poly{ points }, .closed = true }).has_value());
    const boost::shared_ptr<scene::item::Curve> hair = boost::make_shared<scene::item::Curve>(curves);
    hair->style({ .renders = true, .width = 0.25F });
    editor.add(hair);

    // a joint moves the mesh beneath it, and writes nothing of its own
    const boost::shared_ptr<scene::item::Joint> joint = boost::make_shared<scene::item::Joint>();
    const boost::shared_ptr<scene::item::Mesh> worn = boost::make_shared<scene::item::Mesh>(v3d::brep::cube());
    joint->rest({ .position = glm::vec3(0.0F, 77.0F, 0.0F) });
    joint->translation(glm::vec3(0.0F, 2.0F, 0.0F));
    editor.add(joint);
    editor.add(worn);
    editor.parent(worn->id(), joint->id());

    // so does a 2D joint, with its shear
    const boost::shared_ptr<scene::item::flat::Joint> flat = boost::make_shared<scene::item::flat::Joint>();
    const boost::shared_ptr<scene::item::Mesh> sheared = boost::make_shared<scene::item::Mesh>(v3d::brep::cube());
    flat->pose({ .own = { .shear = glm::vec2(0.0F, 45.0F) }, .rest = { .translation = glm::vec2(0.0F, 83.0F) } });
    editor.add(flat);
    editor.add(sheared);
    editor.parent(sheared->id(), flat->id());

    const std::string direct = translated(editor);
    BOOST_TEST(direct == exported(editor));
    BOOST_TEST(direct.find("79") != std::string::npos);
    BOOST_TEST(direct.find("83") != std::string::npos);
    BOOST_TEST(direct.find("camera light") == std::string::npos);
    BOOST_TEST(direct.find("curves \"" + hair->name() + " 2\"") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(translator_a_name_its_kind_holds_is_numbered_test) {
    // a curve of two runs names its second run's instance "Wire 2", as a mesh is named here
    scene::Scene editor;
    const boost::shared_ptr<v3d::curve::Curves> curves = boost::make_shared<v3d::curve::Curves>();
    const std::vector<glm::vec3> points{ { 0, 0, 0 }, { 1, 1, 0 }, { 2, 0, 0 } };
    BOOST_REQUIRE(curves->add({ .shape = v3d::curve::CatmullRom{ points } }).has_value());
    BOOST_REQUIRE(curves->add({ .shape = v3d::curve::Poly{ points }, .closed = true }).has_value());
    const boost::shared_ptr<scene::item::Curve> wire = boost::make_shared<scene::item::Curve>(curves);
    wire->name("Wire");
    wire->style({ .renders = true, .width = 0.25F });
    editor.add(wire);
    const boost::shared_ptr<scene::item::Mesh> mesh = boost::make_shared<scene::item::Mesh>(v3d::brep::cube());
    mesh->name("Wire 2");
    editor.add(mesh);

    const std::string direct = translated(editor);
    BOOST_TEST(direct == exported(editor));
    BOOST_TEST(direct.find("instance \"Wire 2\"") != std::string::npos);
    BOOST_TEST(direct.find("instance \"Wire 2 2\"") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(translator_moving_one_item_sets_its_instance_alone_test) {
    scene::Scene editor;
    const boost::shared_ptr<scene::item::Mesh> moved = boost::make_shared<scene::item::Mesh>(v3d::brep::cube());
    editor.add(moved);
    editor.add(boost::make_shared<scene::item::Mesh>(v3d::brep::plane()));
    moya::Scene made(moya::kinds());
    v3d::editor::render::SceneTranslator translator(&made);
    BOOST_TEST(translator.update(editor, editor.evaluate(), view(), output()));
    made.apply();
    const std::uint64_t built = made.version();

    // nothing moved, so nothing is committed
    BOOST_TEST(!translator.update(editor, editor.evaluate(), view(), output()));
    BOOST_TEST(made.apply() == built);

    moved->translation(glm::vec3(1.0F, 0.0F, 0.0F));
    BOOST_TEST(translator.update(editor, editor.evaluate(), view(), output()));
    made.apply();
    BOOST_TEST(made.version() == built + 1U);
    BOOST_TEST(changes(made, built) == (std::vector<std::string> { "instance modified transform" }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(translator_removing_an_item_removes_its_objects_test) {
    scene::Scene editor;
    const boost::shared_ptr<scene::item::Mesh> gone = boost::make_shared<scene::item::Mesh>(v3d::brep::cube());
    editor.add(gone);
    editor.add(boost::make_shared<scene::item::Mesh>(v3d::brep::plane()));
    moya::Scene made(moya::kinds());
    v3d::editor::render::SceneTranslator translator(&made);
    translator.update(editor, editor.evaluate(), view(), output());
    made.apply();
    const std::uint64_t built = made.version();

    BOOST_REQUIRE(editor.remove(static_cast<unsigned int>(gone->id())));
    BOOST_TEST(translator.update(editor, editor.evaluate(), view(), output()));
    made.apply();
    BOOST_TEST(changes(made, built) == (std::vector<std::string> { "mesh removed", "instance removed" }), boost::test_tools::per_element());
    BOOST_TEST(!made.find("mesh", gone->name()).has_value());
    BOOST_TEST(made.objects("mesh").size() == 1U);
}

BOOST_AUTO_TEST_CASE(translator_a_spot_light_made_a_point_light_loses_its_cone_test) {
    scene::Scene editor;
    const boost::shared_ptr<scene::item::Light> light = boost::make_shared<scene::item::Light>();
    scene::item::Light::Emission emission;
    emission.type = scene::item::Light::Type::Spot;
    emission.cone = 0.5F;
    emission.delta = 0.1F;
    light->emission(emission);
    editor.add(light);
    editor.add(boost::make_shared<scene::item::Mesh>(v3d::brep::cube()));
    moya::Scene made(moya::kinds());
    v3d::editor::render::SceneTranslator translator(&made);
    translator.update(editor, editor.evaluate(), view(), output());
    made.apply();

    // a point light is a sphereLight as a spot light is, so the same object is updated
    emission.type = scene::item::Light::Type::Point;
    light->emission(emission);
    BOOST_TEST(translator.update(editor, editor.evaluate(), view(), output()));
    made.apply();
    BOOST_TEST(moya::describe(made) == translated(editor));
}

BOOST_AUTO_TEST_CASE(translator_a_camera_made_orthographic_loses_its_field_of_view_test) {
    scene::Scene editor;
    editor.add(boost::make_shared<scene::item::Mesh>(v3d::brep::cube()));
    moya::Scene made(moya::kinds());
    v3d::editor::render::SceneTranslator translator(&made);
    v3d::type::camera::Profile deep = view();
    deep.orthographic(false);
    translator.update(editor, editor.evaluate(), deep, output());
    made.apply();

    v3d::type::camera::Profile flat = view();
    flat.orthographic(true);
    BOOST_TEST(translator.update(editor, editor.evaluate(), flat, output()));
    made.apply();

    moya::Scene fresh(moya::kinds());
    v3d::editor::render::SceneTranslator direct(&fresh);
    direct.update(editor, editor.evaluate(), flat, output());
    fresh.apply();
    BOOST_TEST(moya::describe(made) == moya::describe(fresh));
}

/** The names of the instances that place an object. **/
std::vector<std::string> placing(const moya::Scene& made, const moya::Handle& placed) {
    std::vector<std::string> found;
    for (const moya::Handle& instance : made.objects("instance")) {
        const std::optional<moya::Handle> prototype = made.target(instance, "prototype");
        if (prototype && prototype->index == placed.index && prototype->generation == placed.generation) {
            found.push_back(made.name(instance));
        }
    }
    std::sort(found.begin(), found.end());
    return found;
}

BOOST_FIXTURE_TEST_CASE(translator_a_shared_mesh_is_one_prototype_placed_twice_test, Shared) {
    moya::Scene made(moya::kinds());
    v3d::editor::render::SceneTranslator translator(&made);
    translator.update(editor, editor.evaluate(), view(), output());
    made.apply();
    BOOST_TEST(moya::describe(made) == exported(editor));

    // one group named after the first item, which holds the one mesh and is placed by each item
    const std::vector<moya::Handle> groups = made.objects("group");
    BOOST_REQUIRE_EQUAL(groups.size(), 1U);
    BOOST_TEST(made.name(groups[0]) == "Left");
    const std::vector<moya::Handle> meshes = made.objects("mesh");
    BOOST_REQUIRE_EQUAL(meshes.size(), 1U);
    BOOST_TEST(placing(made, groups[0]) == (std::vector<std::string> { "Left 2", "Right" }), boost::test_tools::per_element());
    BOOST_TEST(placing(made, meshes[0]) == (std::vector<std::string> { "Left" }), boost::test_tools::per_element());

    // a geometry only one item renders is a mesh and an instance, as a cube of its own is
    right->shown({ .views = true, .renders = false });
    scene::Scene alone;
    const boost::shared_ptr<scene::item::Mesh> copy = boost::make_shared<scene::item::Mesh>(v3d::brep::cube());
    copy->name("Left");
    alone.add(copy);
    const std::string direct = translated(editor);
    BOOST_TEST(direct == translated(alone));
    BOOST_TEST(direct == exported(editor));
}

BOOST_FIXTURE_TEST_CASE(translator_a_shared_mesh_keeps_in_step_test, Shared) {
    moya::Scene made(moya::kinds());
    v3d::editor::render::SceneTranslator translator(&made);
    translator.update(editor, editor.evaluate(), view(), output());
    made.apply();
    const std::uint64_t built = made.version();

    // moving an item that places the group sets its instance's transformation alone
    right->translation(glm::vec3(4.0F, 0.0F, 0.0F));
    BOOST_TEST(translator.update(editor, editor.evaluate(), view(), output()));
    made.apply();
    BOOST_TEST(changes(made, built) == (std::vector<std::string> { "instance modified transform" }), boost::test_tools::per_element());

    // an item given geometry of its own leaves the group, and the scene is as one made afresh
    right->geometry(v3d::brep::cube());
    BOOST_TEST(translator.update(editor, editor.evaluate(), view(), output()));
    made.apply();
    BOOST_TEST(moya::describe(made) == translated(editor));
    BOOST_TEST(made.objects("group").empty());

    // and shared again, it places the group once more
    right->geometry(left->geometry());
    BOOST_TEST(translator.update(editor, editor.evaluate(), view(), output()));
    made.apply();
    BOOST_TEST(moya::describe(made) == translated(editor));
    BOOST_TEST(made.objects("group").size() == 1U);
}

/** Every face of a mesh. **/
std::vector<v3d::brep::Index> everyFace(const v3d::brep::BRep& mesh) {
    std::vector<v3d::brep::Index> faces(mesh.faceCount());
    for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
        faces[face] = face;
    }
    return faces;
}

BOOST_AUTO_TEST_CASE(translator_a_mesh_of_attributes_describes_as_the_rib_export_does_test) {
    // a smooth cylinder with a painted point, and a cube with a painted face
    const boost::shared_ptr<v3d::brep::BRep> round = v3d::brep::cylinder();
    BOOST_REQUIRE(v3d::brep::setFlat(*round, everyFace(*round), false).has_value());
    BOOST_REQUIRE(v3d::brep::setColor(*round, v3d::brep::Domain::Point, { 0 }, glm::vec4(1.0F, 0.0F, 0.0F, 1.0F)).has_value());
    const boost::shared_ptr<v3d::brep::BRep> box = v3d::brep::cube();
    BOOST_REQUIRE(v3d::brep::setColor(*box, v3d::brep::Domain::Face, { 2 }, glm::vec4(0.0F, 1.0F, 0.0F, 1.0F)).has_value());
    scene::Scene editor;
    editor.add(boost::make_shared<scene::item::Mesh>(round));
    const boost::shared_ptr<scene::item::Mesh> boxed = boost::make_shared<scene::item::Mesh>(box);
    boxed->translation(glm::vec3(3.0F, 0.0F, 0.0F));
    editor.add(boxed);

    const std::string direct = translated(editor);
    BOOST_TEST(direct == exported(editor));
    BOOST_TEST_MESSAGE(direct);
    BOOST_TEST(direct.find("    N normal[") != std::string::npos);
    BOOST_TEST(direct.find("    st float2[") != std::string::npos);
    BOOST_TEST(direct.find("    Cs colour[") != std::string::npos);
}

BOOST_AUTO_TEST_CASE(translator_a_mesh_that_loses_a_primvar_is_made_again_test) {
    scene::Scene editor;
    const boost::shared_ptr<v3d::brep::BRep> round = v3d::brep::cylinder();
    BOOST_REQUIRE(v3d::brep::setFlat(*round, everyFace(*round), false).has_value());
    editor.add(boost::make_shared<scene::item::Mesh>(round));
    moya::Scene made(moya::kinds());
    v3d::editor::render::SceneTranslator translator(&made);
    translator.update(editor, editor.evaluate(), view(), output());
    made.apply();
    std::uint64_t built = made.version();

    // one flat face parts the normals at its corners, which declares N again
    BOOST_REQUIRE(v3d::brep::setFlat(*round, { 0 }, true).has_value());
    BOOST_TEST(translator.update(editor, editor.evaluate(), view(), output()));
    made.apply();
    BOOST_TEST(moya::describe(made) == translated(editor));
    BOOST_TEST(changes(made, built) == (std::vector<std::string> { "mesh modified N" }), boost::test_tools::per_element());
    built = made.version();

    // every face flat leaves no N, and the mesh is made again without it
    BOOST_REQUIRE(v3d::brep::setFlat(*round, everyFace(*round), true).has_value());
    BOOST_TEST(translator.update(editor, editor.evaluate(), view(), output()));
    made.apply();
    BOOST_TEST(moya::describe(made) == translated(editor));
    BOOST_TEST(moya::describe(made).find("    N normal[") == std::string::npos);
    BOOST_TEST(made.objects("mesh").size() == 1U);
}

BOOST_AUTO_TEST_CASE(translator_the_moya_delegate_keeps_its_scene_in_step_test) {
    scene::Scene editor;
    const boost::shared_ptr<scene::item::Mesh> cube = boost::make_shared<scene::item::Mesh>(v3d::brep::cube());
    editor.add(cube);
    v3d::editor::render::MoyaDelegate delegate(boost::make_shared<v3d::log::Logger>());
    delegate.render(editor, view(), output().settings);
    // the retained scene is read once the render has applied it and no longer runs
    delegate.cancel();
    BOOST_TEST(delegate.retained().find("instance", cube->name()).has_value());
    BOOST_TEST(delegate.retained().find("options", "options").has_value());
}

/** Two items that deform one geometry apart are two meshes, as the RIB export writes them. **/
BOOST_FIXTURE_TEST_CASE(translator_a_deformed_mesh_describes_as_the_rib_export_does_test, Shared) {
    BOOST_REQUIRE(editor.deformers(left->id(), v3d::editor::test::offset(1, 2.0F)));
    const std::string one = translated(editor);
    BOOST_TEST(one == exported(editor));
    BOOST_REQUIRE(editor.deformers(right->id(), v3d::editor::test::offset(2, 2.0F)));
    const std::string both = translated(editor);
    BOOST_TEST(both == exported(editor));
    BOOST_TEST(both != one);
    BOOST_TEST(both.find("group \"") == std::string::npos);
}

/**
 * A frame that moves the points of a mesh sends that mesh's points alone, and one that moves none
 * sends nothing.
 **/
BOOST_AUTO_TEST_CASE(translator_a_deforming_mesh_is_sent_when_its_shape_changes_test) {
    scene::Scene editor;
    const boost::shared_ptr<scene::item::Mesh> cube = boost::make_shared<scene::item::Mesh>(v3d::brep::cube());
    editor.add(cube);
    editor.add(boost::make_shared<scene::item::Mesh>(v3d::brep::plane()));
    BOOST_REQUIRE(editor.deformers(cube->id(), v3d::editor::test::offset(7, 0.0F)));
    v3d::animation::Curve curve;
    curve.set(1.0F, 1.0F);
    curve.set(11.0F, 3.0F);
    BOOST_REQUIRE(editor.curve(cube->id(), scene::deform::Stack::path(7, "x"), curve));

    moya::Scene made(moya::kinds());
    v3d::editor::render::SceneTranslator translator(&made);
    BOOST_TEST(translator.update(editor, editor.evaluate(1.0F), view(), output()));
    made.apply();
    const std::uint64_t built = made.version();
    // the curve holds before its first key
    BOOST_TEST(!translator.update(editor, editor.evaluate(0.0F), view(), output()));

    const scene::evaluation::Evaluation later = editor.evaluate(6.0F);
    BOOST_TEST(translator.update(editor, later, view(), output()));
    made.apply();
    BOOST_TEST(changes(made, built) == (std::vector<std::string> { "mesh modified P" }), boost::test_tools::per_element());
    moya::Scene fresh(moya::kinds());
    v3d::editor::render::SceneTranslator direct(&fresh);
    direct.update(editor, later, view(), output());
    fresh.apply();
    BOOST_TEST(moya::describe(made) == moya::describe(fresh));

    // the source and the revision alone say whether to make the mesh again
    scene::evaluation::Shape shape = later.shape(*cube);
    shape.geometry = v3d::brep::plane();
    scene::evaluation::Evaluation given = later;
    given.shape(cube->id(), shape);
    BOOST_TEST(!translator.update(editor, given, view(), output()));
    shape.revision++;
    given.shape(cube->id(), shape);
    BOOST_TEST(translator.update(editor, given, view(), output()));
}

};  // namespace
