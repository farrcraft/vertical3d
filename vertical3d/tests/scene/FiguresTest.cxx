/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/image/Area.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Figures.h>

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
namespace image = v3d::editor::scene::image;
using v3d::editor::scene::item::Group;
using v3d::editor::test::Puppet;

BOOST_AUTO_TEST_SUITE(scene_figures_test)

/**
 * A figure's joints are the 2D joints in an unbroken chain up to it. One beneath an item of another
 * kind is in no figure, though the item is beneath a joint of one.
 **/
BOOST_AUTO_TEST_CASE(a_figure_has_the_joints_in_a_chain_up_to_it) {
    const Puppet puppet;
    const boost::shared_ptr<Group> prop = boost::make_shared<Group>();
    puppet.scene->add(prop);
    BOOST_REQUIRE(puppet.scene->parent(prop->id(), puppet.arm->id()));
    const boost::shared_ptr<flat::Joint> loose = puppet.joint("loose", prop);
    BOOST_CHECK(v3d::editor::scene::figureWith(*puppet.scene, puppet.figure) == puppet.figure);
    BOOST_CHECK(v3d::editor::scene::figureWith(*puppet.scene, puppet.arm) == puppet.figure);
    BOOST_CHECK(!v3d::editor::scene::figureWith(*puppet.scene, prop));
    BOOST_CHECK(!v3d::editor::scene::figureWith(*puppet.scene, loose));
    BOOST_CHECK(!v3d::editor::scene::figureWith(*puppet.scene, nullptr));

    // a slot on it is refused
    flat::Setup setup = puppet.figure->setup();
    setup.slots[0].joint = loose->documentId();
    BOOST_CHECK(!puppet.scene->setup(puppet.figure->id(), setup).has_value());
}

/**
 * A joint taken out of the scene takes the slots on it and beneath it, with their attachments and
 * what the skins hold of them.
 **/
BOOST_AUTO_TEST_CASE(a_removed_joint_takes_its_slots) {
    const Puppet puppet;
    const flat::Setup was = puppet.figure->setup();
    puppet.scene->remove(puppet.arm->id());
    const flat::Setup& left = puppet.figure->setup();
    BOOST_REQUIRE_EQUAL(left.slots.size(), 1U);
    BOOST_CHECK(left.slots.front() == was.slots[1]);
    BOOST_REQUIRE_EQUAL(left.attachments.size(), 1U);
    BOOST_CHECK(left.attachments.front() == was.attachments[0]);
    BOOST_CHECK(left.skins.front().attachments == std::vector<std::int64_t>{ was.attachments[0].id });

    const Puppet whole;
    whole.scene->remove(whole.body->id());
    BOOST_CHECK(whole.figure->setup().slots.empty());
    BOOST_CHECK(whole.figure->setup().attachments.empty());
    BOOST_CHECK_EQUAL(whole.figure->setup().skins.size(), 1U);
}

/**
 * A joint that slots stand on, or that is above one, stays in its figure. One that carries none can
 * leave, and any can move within the figure.
 **/
BOOST_AUTO_TEST_CASE(a_joint_with_slots_stays_in_its_figure) {
    const Puppet puppet;
    const boost::shared_ptr<flat::Joint> tail = puppet.joint("tail", puppet.arm);
    const boost::shared_ptr<flat::Figure> other = boost::make_shared<flat::Figure>();
    puppet.scene->add(other);
    BOOST_CHECK(!puppet.scene->parent(puppet.body->id(), 0));
    BOOST_CHECK(!puppet.scene->parent(puppet.arm->id(), other->id()));
    BOOST_CHECK(puppet.scene->parent(puppet.arm->id()) == puppet.body);
    BOOST_CHECK((v3d::editor::scene::cutOff(*puppet.scene, puppet.body, other).slots == std::vector<std::string>{ "arm", "body" }));
    BOOST_CHECK(v3d::editor::scene::cutOff(*puppet.scene, tail, other).empty());
    BOOST_CHECK(puppet.scene->parent(tail->id(), other->id()));
    BOOST_CHECK(puppet.scene->parent(puppet.arm->id(), puppet.figure->id()));
    BOOST_CHECK(puppet.scene->parent(puppet.figure->id(), other->id()));
}

/**
 * An image file is held under an id and a name of its own, and its parts take ids of the document.
 * Each change to the list moves the scene's revision.
 **/
BOOST_AUTO_TEST_CASE(an_image_file_is_a_record_of_the_scene) {
    v3d::editor::scene::Scene scene;
    v3d::editor::scene::Scene::Revision revision = scene.revision();
    const auto moved = [&]() {
        const v3d::editor::scene::Scene::Revision was = std::exchange(revision, scene.revision());
        return !(was == revision);
    };
    const auto first = scene.add(image::File{ .id = {}, .name = "hat", .path = "assets/hat.png", .parts = { { .name = "whole" } } });
    BOOST_REQUIRE(first.has_value());
    BOOST_CHECK(moved());
    BOOST_CHECK(!(*first)->id.nil());
    BOOST_CHECK_EQUAL((*first)->parts.front().id, 1);
    BOOST_CHECK_EQUAL(scene.nextDocumentId(), 2);
    const auto second = scene.add(image::File{ .id = {}, .name = "hat", .path = "assets/old/hat.png", .parts = { { .name = "whole" } } });
    BOOST_REQUIRE(second.has_value());
    BOOST_CHECK_EQUAL((*second)->name, "hat.001");
    BOOST_CHECK(scene.imageOf(2) == *second);
    BOOST_CHECK(!scene.imageOf(3));
    BOOST_CHECK(!scene.add(**first).has_value());

    // an edit puts another record in the place of the old one, which stays as it was
    moved();
    image::File changed = **first;
    changed.path = "assets/new hat.png";
    changed.name = "a hat";
    BOOST_REQUIRE(scene.replace(changed).has_value());
    BOOST_CHECK(moved());
    BOOST_CHECK_EQUAL(scene.images().size(), 2U);
    BOOST_CHECK_EQUAL(scene.image((*first)->id)->path, "assets/new hat.png");
    BOOST_CHECK_EQUAL((*first)->path, "assets/hat.png");
    BOOST_CHECK(scene.removeImage((*first)->id));
    BOOST_CHECK(moved());
    BOOST_CHECK(!scene.image((*first)->id));
    BOOST_CHECK(!scene.removeImage((*first)->id));
    BOOST_CHECK(!scene.replace(changed).has_value());
    scene.clear();
    BOOST_CHECK(scene.images().empty());
}

/**
 * An image file that cannot be one is refused, and changes nothing.
 **/
BOOST_AUTO_TEST_CASE(an_image_file_out_of_range_is_refused) {
    const Puppet puppet;
    // makes the whole image a layer, which is sound until it is changed
    const auto hat = [](image::File* file) {
        file->parts[0].layer = image::Layer{ .name = "hat", .image = "assets/layers/hat.png" };
        return &*file->parts[0].layer;
    };
    const std::vector<std::function<void(image::File*)>> wrongs{
        [](image::File* file) { file->path.clear(); },
        [](image::File* file) { file->size.x = 0U; },
        [](image::File* file) { file->pixelsPerUnit = 0.0F; },
        [](image::File* file) { file->parts[1].id = file->parts[0].id; },
        [](image::File* file) { file->parts[1].id = 9000; },
        [](image::File* file) { file->parts[1].area = image::Area{ .corner = glm::uvec2(60U, 0U), .size = glm::uvec2(5U, 1U) }; },
        [](image::File* file) { file->parts[1].area = image::Area{ .corner = glm::uvec2(4294967295U, 0U), .size = glm::uvec2(2U, 1U) }; },
        [](image::File* file) { file->parts[1].area = image::Area{ .size = glm::uvec2(0U, 1U) }; },
        [](image::File* file) { file->parts.pop_back(); },
        [&hat](image::File* file) { file->parts[1].layer = *hat(file); },
        [&hat](image::File* file) { hat(file)->frame.size.y = 0U; },
        [&hat](image::File* file) { hat(file)->frame = { .corner = glm::ivec2(2147483647, 0), .size = glm::uvec2(1U) }; },
        [&hat](image::File* file) { hat(file)->image.clear(); },
        [&hat](image::File* file) { hat(file)->image = "C:/art/hat.png"; },
        [&hat](image::File* file) { hat(file)->image = "/art/hat.png"; },
        [&hat](image::File* file) { hat(file)->image = "assets/../../hat.png"; },
        [&hat](image::File* file) { hat(file)->image = "assets/layers/"; },
        [&hat](image::File* file) { hat(file)->image = "assets\\..\\..\\hat.png"; },
    };
    const v3d::editor::scene::Scene::Revision revision = puppet.scene->revision();
    for (const std::function<void(image::File*)>& wrong : wrongs) {
        image::File file = *puppet.atlas;
        wrong(&file);
        BOOST_CHECK(!puppet.scene->replace(file).has_value());
    }
    // another file cannot take a part's id
    BOOST_CHECK(!puppet.scene->add(image::File{ .id = {}, .name = "b", .path = "b.png", .parts = { puppet.atlas->parts[0] } }).has_value());
    BOOST_CHECK(puppet.scene->revision() == revision);
    BOOST_CHECK(puppet.scene->image(puppet.atlas->id) == puppet.atlas);
}

/**
 * Whether a path is within a project is the same on every platform, wherever the path was written.
 **/
BOOST_AUTO_TEST_CASE(a_path_within_a_project_is_told_alike_on_every_platform) {
    for (const std::string inside : { "hat.png", "assets/layers/hat.png", "assets\\layers\\hat.png", "assets/..hat.png", "assets/a:b.png" }) {
        BOOST_TEST(image::File::inProject(inside), inside);
    }
    for (const std::string outside : { "", "/art/hat.png", "//host/art/hat.png", "\\art\\hat.png", "\\\\host\\art\\hat.png", "C:/art/hat.png",
        "C:\\art\\hat.png", "c:hat.png", "C:", "../hat.png", "assets/../../hat.png", "..\\hat.png", "assets\\..\\..\\hat.png", "./hat.png", "assets/..",
        "assets/", "assets\\" }) {
        BOOST_TEST(!image::File::inProject(outside), outside);
    }
}

/**
 * A layer can reach past its canvas on any side. The scene goes on knowing the PNG of each layer it
 * had until it is cleared, one that was replaced and one whose file was taken out included.
 **/
BOOST_AUTO_TEST_CASE(a_layers_image_is_known_until_the_scene_is_cleared) {
    v3d::editor::scene::Scene scene;
    image::Layer hat{ .id = 4294967295U, .name = "hat", .frame = { .corner = glm::ivec2(-40, 90), .size = glm::uvec2(300U, 20U) }, .image = "assets/layers/a.png" };
    const auto held = scene.add(image::File{ .id = {}, .name = "cat", .path = "cat.psd", .size = glm::uvec2(100U), .parts = { { .name = "hat", .layer = hat } } });
    BOOST_REQUIRE_MESSAGE(held.has_value(), (held ? std::string() : held.error().reason));
    BOOST_CHECK((*held)->parts.front().size((*held)->size) == glm::uvec2(300U, 20U));

    image::File painted = **held;
    hat.image = "assets/layers/b.png";
    painted.parts.front().layer = hat;
    BOOST_REQUIRE(scene.replace(painted).has_value());
    image::File refused = painted;
    hat.image = "assets/layers/c.png";
    refused.parts.front().layer = hat;
    refused.size.x = 0U;
    BOOST_REQUIRE(!scene.replace(refused).has_value());
    BOOST_REQUIRE(scene.removeImage(painted.id));
    BOOST_CHECK(scene.layersNamed() == (std::set<std::string>{ "assets/layers/a.png", "assets/layers/b.png" }));
    scene.clear();
    BOOST_CHECK(scene.layersNamed().empty());
}

/**
 * A part that a figure shows stays, and the scene says what shows it.
 **/
BOOST_AUTO_TEST_CASE(a_shown_part_stays) {
    const Puppet puppet;
    const std::int64_t hand = puppet.atlas->parts[2].id;
    const std::vector<v3d::editor::scene::Scene::Showed> showing = puppet.scene->showing(hand);
    BOOST_REQUIRE_EQUAL(showing.size(), 2U);
    BOOST_CHECK(showing.front().figure == puppet.figure);
    BOOST_CHECK_EQUAL(showing.front().attachment, puppet.figure->setup().attachments[1].id);
    BOOST_CHECK(!puppet.scene->removeImage(puppet.atlas->id));
    BOOST_CHECK_EQUAL(puppet.scene->images().size(), 1U);
    puppet.scene->remove(puppet.figure->id());
    BOOST_CHECK(puppet.scene->showing(hand).empty());
    BOOST_CHECK(puppet.scene->removeImage(puppet.atlas->id));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
