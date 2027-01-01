/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/animation/rig/Image.h>
#include <api/animation/rig/Rig.h>
#include <api/brep/BRep.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/scene/figure/Rigs.h>
#include <vertical3d/src/scene/figure/Source.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Figures.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
using v3d::editor::scene::figure::Rigs;
using v3d::editor::scene::figure::Translation;
using v3d::editor::test::Puppet;

/**
 * The rig of a puppet, which it has to have.
 **/
boost::shared_ptr<const Translation> rigOf(const Puppet& puppet, Rigs* rigs) {
    const Rigs::Made made = rigs->of(*puppet.scene, *puppet.figure);
    BOOST_REQUIRE(made.has_value());
    return *made;
}

BOOST_AUTO_TEST_SUITE(figure_rigs_test)

/**
 * One rig serves a whole playback, and a pose, a key, a move of the figure and a joint of another
 * figure as well.
 **/
BOOST_AUTO_TEST_CASE(a_rig_is_kept_while_the_structure_is) {
    const Puppet puppet;
    BOOST_REQUIRE(puppet.scene->curve(puppet.arm->id(), "rotation", v3d::animation::Curve({ { .frame = 0.0F, .value = 0.0F }, { .frame = 20.0F, .value = 90.0F } })));
    Rigs rigs;
    const boost::shared_ptr<const Translation> first = rigOf(puppet, &rigs);
    for (int frame = 0; frame <= 20; frame++) {
        puppet.scene->frame(frame);
        BOOST_CHECK(rigOf(puppet, &rigs) == first);
    }
    const Puppet other(puppet.scene);
    const std::vector<std::function<void()>> changes{
        [&]() { puppet.arm->pose({ .own = { .translation = glm::vec2(1.0F, 2.0F), .rotation = 30.0F } }); },
        [&]() { BOOST_REQUIRE(puppet.scene->curve(puppet.body->id(), "scale.x", v3d::animation::Curve({ { .frame = 0.0F, .value = 2.0F } }))); },
        [&]() { puppet.figure->translation(glm::vec3(1.0F)); },
        [&]() { puppet.figure->shown({ .views = false }); },
        [&]() { puppet.arm->selected(true); },
        [&]() { other.joint("tail", other.arm); },
    };
    for (const std::function<void()>& change : changes) {
        change();
        BOOST_CHECK(rigOf(puppet, &rigs) == first);
    }
    BOOST_CHECK_EQUAL(rigs.made(), 1U);
}

/**
 * Each change to what the rig holds makes it once more, and a change taken back does too.
 **/
BOOST_AUTO_TEST_CASE(a_rig_is_made_again_when_the_structure_changes) {
    const Puppet puppet;
    Rigs rigs;
    boost::shared_ptr<const Translation> last = rigOf(puppet, &rigs);
    const auto edit = [&puppet](const std::function<void(flat::Setup*)>& change) {
        flat::Setup setup = puppet.figure->setup();
        change(&setup);
        BOOST_REQUIRE(puppet.scene->setup(puppet.figure->id(), setup).has_value());
    };
    const std::vector<std::pair<std::string, std::function<void()>>> changes{
        { "a new slot", [&]() {
            const std::int64_t next = puppet.scene->nextDocumentId();
            puppet.scene->nextDocumentId(next + 1);
            edit([&](flat::Setup* setup) { setup->slots.push_back({ .id = next, .name = "hat", .joint = puppet.body->documentId() }); });
        } },
        { "a move in the draw order", [&]() { edit([](flat::Setup* setup) { std::swap(setup->slots[0], setup->slots[1]); }); } },
        { "a slot's colour", [&]() { edit([](flat::Setup* setup) { setup->slots[0].colour.r = 0.5F; }); } },
        { "a rest", [&]() { puppet.arm->pose({ .rest = { .rotation = 5.0F } }); } },
        { "a length", [&]() { puppet.arm->length(3.0F); } },
        { "a name in the rig", [&]() { puppet.arm->givenName("limb"); } },
        { "a new joint", [&]() { puppet.joint("tail", puppet.arm); } },
        { "another parent", [&]() { BOOST_REQUIRE(puppet.scene->parent(puppet.arm->id(), puppet.figure->id())); } },
        { "an image's path", [&]() {
            v3d::editor::scene::image::File file = *puppet.atlas;
            file.path = "assets/other.png";
            BOOST_REQUIRE(puppet.scene->replace(file).has_value());
        } },
    };
    std::size_t count = 1;
    for (const auto& [name, change] : changes) {
        BOOST_TEST_CONTEXT(name) {
            change();
            const boost::shared_ptr<const Translation> next = rigOf(puppet, &rigs);
            BOOST_CHECK(next != last);
            BOOST_CHECK(rigOf(puppet, &rigs) == next);
            BOOST_CHECK_EQUAL(rigs.made(), ++count);
            last = next;
        }
    }
    BOOST_CHECK_EQUAL(last->rig.slots.size(), 3U);
    BOOST_CHECK_EQUAL(last->rig.joints.size(), 3U);
    BOOST_CHECK_EQUAL(last->rig.images.front().texture, "assets/other.png");
}

/**
 * A rig made again takes the meshes that are as they were from the one before. It is the rig that
 * is made from nothing, after a change to one mesh's weights or points and after one to a joint.
 *
 * Passes before the change: a mesh can be out of date only where `Rigs` keeps it from the rig
 * before, and that reuse is part of the same change.
 **/
BOOST_AUTO_TEST_CASE(a_rig_made_again_is_the_one_made_from_nothing) {
    namespace figure = v3d::editor::command::figure;
    namespace rig = v3d::animation::rig;
    const Puppet puppet;
    const auto done = [](const figure::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    };
    const figure::Change::Subject torso{ .scene = puppet.scene, .figure = puppet.figure, .slot = "body", .region = "torso" };
    const figure::Change::Subject wave{ .scene = puppet.scene, .figure = puppet.figure, .slot = "arm", .region = "wave" };
    for (const figure::Change::Subject& each : { torso, wave }) {
        done(figure::makeMesh(each, {}));
        done(figure::bindRegion(each, { puppet.body, puppet.arm }));
    }
    // every number of every mesh of a rig
    const auto numbers = [](const Translation& made) {
        std::vector<float> all;
        for (const rig::Attachment& each : made.rig.attachments) {
            const auto* const mesh = std::get_if<rig::attachment::Mesh>(&each);
            if (mesh == nullptr) {
                continue;
            }
            for (std::size_t point = 0; point < mesh->vertices.positions.size(); point++) {
                all.push_back(mesh->vertices.positions[point].x);
                all.push_back(mesh->vertices.positions[point].y);
                for (const rig::attachment::Vertices::Influence& share : mesh->vertices.influences.at(point)) {
                    all.push_back(static_cast<float>(share.joint));
                    all.push_back(share.weight);
                }
            }
        }
        return all;
    };
    Rigs rigs;
    std::vector<float> last = numbers(*rigOf(puppet, &rigs));
    const std::vector<std::pair<std::string, std::function<void()>>> changes{
        { "weights", [&]() { done(figure::weighRegion(torso, { .points = { 0 }, .joint = puppet.arm, .weight = 0.3F })); } },
        { "the other's weights", [&]() { done(figure::weighRegion(wave, { .points = { 1 }, .joint = puppet.body, .weight = 0.6F })); } },
        { "a point moved in place", [&]() {
            const boost::shared_ptr<v3d::brep::BRep> geometry = puppet.figure->setup().attachments.front().geometry();
            geometry->vertex(0)->point(glm::vec3(0.1F, 0.2F, 0.0F));
            geometry->touch();
            puppet.figure->translation(glm::vec3(1.0F));
        } },
        { "the joints in another order", [&]() {
            BOOST_REQUIRE(puppet.scene->parent(puppet.arm->id(), puppet.figure->id()));
            BOOST_REQUIRE(puppet.scene->parent(puppet.body->id(), puppet.arm->id()));
        } },
    };
    for (const auto& [name, change] : changes) {
        BOOST_TEST_CONTEXT(name) {
            change();
            const std::vector<float> again = numbers(*rigOf(puppet, &rigs));
            const auto fresh = Translation::of(v3d::editor::scene::figure::Source::of(*puppet.scene, *puppet.figure));
            BOOST_REQUIRE(fresh.has_value());
            BOOST_TEST(again == numbers(*fresh), boost::test_tools::per_element());
            BOOST_CHECK(again != last);
            last = again;
        }
    }
}

/**
 * A layer is shown by the whole of its own PNG, wherever its frame lies on the painting. Other
 * pixels are another PNG, and so another rig. A layer marked missing shows what it did.
 **/
BOOST_AUTO_TEST_CASE(a_layer_is_shown_by_its_own_image) {
    const Puppet puppet;
    Rigs rigs;
    v3d::editor::scene::image::File file = *puppet.atlas;
    file.path = "art/cat.psd";
    file.parts[1].area.reset();
    v3d::editor::scene::image::Layer layer{ .name = "torso", .frame = { .corner = glm::ivec2(-8, 4), .size = glm::uvec2(16U, 32U) }, .image = "assets/layers/a.png" };
    const auto torso = [&]() {
        file.parts[1].layer = layer;
        BOOST_REQUIRE(puppet.scene->replace(file).has_value());
        const boost::shared_ptr<const Translation> made = rigOf(puppet, &rigs);
        const auto& images = made->rig.images;
        const auto found = std::ranges::find_if(images, [](const auto& each) { return each.texture.starts_with("assets/layers/"); });
        BOOST_REQUIRE(found != images.end());
        BOOST_CHECK(found->min == glm::vec2(0.0F));
        BOOST_CHECK(found->max == glm::vec2(1.0F));
        // the parts that are not layers are still on the file itself
        BOOST_CHECK_EQUAL(std::ranges::count(images, "art/cat.psd", &v3d::animation::rig::Image::texture), 2);
        return found->texture;
    };
    BOOST_CHECK_EQUAL(torso(), "assets/layers/a.png");
    layer.image = "assets/layers/b.png";
    BOOST_CHECK_EQUAL(torso(), "assets/layers/b.png");
    layer.missing = true;
    BOOST_CHECK_EQUAL(torso(), "assets/layers/b.png");
    BOOST_CHECK_EQUAL(rigs.made(), 2U);
}

/**
 * Each figure of a scene has a rig of its own, and a figure that is taken out leaves the others'.
 **/
BOOST_AUTO_TEST_CASE(each_figure_has_a_rig) {
    const Puppet puppet;
    const Puppet other(puppet.scene);
    Rigs rigs;
    const boost::shared_ptr<const Translation> first = rigOf(puppet, &rigs);
    const boost::shared_ptr<const Translation> second = rigOf(other, &rigs);
    BOOST_CHECK(first != second);
    BOOST_CHECK_EQUAL(rigs.made(), 2U);
    BOOST_CHECK_EQUAL(second->rig.joints.front().name, other.body->rigName());
    puppet.scene->remove(puppet.figure->id());
    BOOST_CHECK(rigOf(other, &rigs) == second);
    BOOST_CHECK_EQUAL(rigs.made(), 2U);
}

/**
 * A figure that can have no rig is not tried again until it changes.
 **/
BOOST_AUTO_TEST_CASE(a_failure_is_kept) {
    const Puppet puppet;
    const flat::Setup whole = puppet.figure->setup();
    flat::Setup setup = whole;
    setup.slots[0].joint = 9000;
    BOOST_REQUIRE(puppet.figure->setup(setup).has_value());
    Rigs rigs;
    BOOST_CHECK(!rigs.of(*puppet.scene, *puppet.figure).has_value());
    puppet.scene->frame(3);
    BOOST_CHECK(!rigs.of(*puppet.scene, *puppet.figure).has_value());
    BOOST_CHECK_EQUAL(rigs.made(), 1U);
    BOOST_REQUIRE(puppet.figure->setup(whole).has_value());
    rigOf(puppet, &rigs);
    BOOST_CHECK_EQUAL(rigs.made(), 2U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
