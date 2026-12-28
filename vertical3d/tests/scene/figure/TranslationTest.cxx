/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/animation/rig/attachment/BoundingBox.h>
#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>
#include <api/brep/Attributes.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Layer.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Outlines.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/figure/Places.h>
#include <vertical3d/src/scene/figure/Source.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Figures.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace figure = v3d::editor::scene::figure;
namespace flat = v3d::editor::scene::item::flat;
namespace rig = v3d::animation::rig;
using v3d::editor::test::Puppet;

/**
 * A puppet whose joints rest away from their parents and are posed, with a tail beneath the body
 * that the scene holds after the arm.
 **/
struct Posed : Puppet {
    Posed() : tail(joint("tail", body)) {
        body->pose({ .own = { .rotation = 20.0F }, .rest = { .translation = glm::vec2(1.0F, 2.0F), .rotation = 15.0F, .scale = glm::vec2(2.0F, 0.5F) } });
        body->length(0.75F);
        arm->pose({ .own = { .rotation = -50.0F, .shear = glm::vec2(5.0F, 0.0F) },
            .rest = { .translation = glm::vec2(2.0F, 0.0F), .rotation = 400.0F, .shear = glm::vec2(0.0F, 12.0F) }, .inherit = flat::Inherit::NoScale });
    }

    std::expected<figure::Translation, v3d::type::Failure> translated() const {
        return figure::Translation::of(figure::Source::of(*scene, *this->figure));
    }

    boost::shared_ptr<flat::Joint> tail;
};

/**
 * The rig of a Posed, written by hand.
 **/
rig::Rig byHand() {
    rig::Rig made;
    made.name = "Figure";
    made.joints = { { .name = "body", .parent = -1, .translation = glm::vec2(1.0F, 2.0F), .rotation = glm::radians(15.0F), .scale = glm::vec2(2.0F, 0.5F), .length = 0.75F },
        { .name = "arm", .parent = 0, .translation = glm::vec2(2.0F, 0.0F), .rotation = glm::radians(400.0F), .shear = glm::radians(glm::vec2(0.0F, 12.0F)),
            .inherit = rig::Joint::Inherit::NoScale, .length = 1.0F },
        { .name = "tail", .parent = 0, .length = 1.0F } };
    made.slots = { { .name = "arm", .joint = 1, .names = { "wave", "fist" }, .attachment = 0, .colour = glm::vec4(1.0F, 0.5F, 0.25F, 0.75F),
                       .dark = glm::vec3(0.1F, 0.2F, 0.3F), .blend = rig::Slot::Blend::Additive },
        { .name = "body", .joint = 0, .names = { "torso" }, .attachment = 0, .dark = {} } };
    made.images = { { .texture = "assets/atlas.png", .min = glm::vec2(0.125F, 0.0F), .max = glm::vec2(0.375F, 1.0F) },
        { .texture = "assets/atlas.png", .min = glm::vec2(0.75F, 0.5F), .max = glm::vec2(1.0F, 1.0F) }, { .texture = "assets/atlas.png" } };
    made.attachments = { rig::attachment::Region{ .size = glm::vec2(0.3F, 0.6F), .images = { .images = { 0 } } },
        rig::attachment::Region{ .translation = glm::vec2(0.5F, -0.1F), .rotation = glm::radians(400.0F), .scale = glm::vec2(1.0F, -2.0F), .size = glm::vec2(0.7F, 0.2F),
            .colour = glm::vec4(0.9F, 0.8F, 0.7F, 0.6F), .images = { .images = { 1, 2 }, .setup = 1 } },
        rig::attachment::Region{ .images = { .images = { 1 } } } };
    made.skins = { { .name = "default", .attachments = { { { 1, 0 }, 0 }, { { 0, 0 }, 1 }, { { 0, 1 }, 2 } }, .joints = {} } };
    return made;
}

void checkRegions(const rig::Attachment& made, const rig::Attachment& wanted) {
    const auto& [translation, rotation, scale, size, colour, images] = std::get<rig::attachment::Region>(made);
    const rig::attachment::Region& region = std::get<rig::attachment::Region>(wanted);
    BOOST_CHECK(translation == region.translation && scale == region.scale && size == region.size && colour == region.colour);
    BOOST_CHECK_EQUAL(rotation, region.rotation);
    BOOST_CHECK(images.images == region.images.images);
    BOOST_CHECK_EQUAL(images.setup, region.images.setup);
}

BOOST_AUTO_TEST_SUITE(figure_translation_test)

/**
 * Each joint, slot, image, attachment and skin is what a rig written by hand has.
 **/
BOOST_AUTO_TEST_CASE(a_figure_is_the_rig_written_by_hand) {
    const Posed posed;
    const auto found = posed.translated();
    BOOST_REQUIRE(found.has_value());
    const rig::Rig& made = found->rig;
    const rig::Rig wanted = byHand();
    BOOST_CHECK_EQUAL(made.name, posed.figure->name());
    BOOST_REQUIRE_EQUAL(made.joints.size(), wanted.joints.size());
    for (std::size_t index = 0; index < wanted.joints.size(); index++) {
        const rig::Joint& joint = made.joints[index];
        const rig::Joint& same = wanted.joints[index];
        BOOST_TEST_CONTEXT(same.name) {
            BOOST_CHECK_EQUAL(joint.name, same.name);
            BOOST_CHECK_EQUAL(joint.parent, same.parent);
            BOOST_CHECK(joint.translation == same.translation && joint.scale == same.scale && joint.shear == same.shear);
            BOOST_CHECK_EQUAL(joint.rotation, same.rotation);
            BOOST_CHECK(joint.inherit == same.inherit);
            BOOST_CHECK_EQUAL(joint.length, same.length);
        }
    }
    BOOST_REQUIRE_EQUAL(made.slots.size(), wanted.slots.size());
    for (std::size_t index = 0; index < wanted.slots.size(); index++) {
        const rig::Slot& slot = made.slots[index];
        const rig::Slot& same = wanted.slots[index];
        BOOST_TEST_CONTEXT(same.name) {
            BOOST_CHECK_EQUAL(slot.name, same.name);
            BOOST_CHECK_EQUAL(slot.joint, same.joint);
            BOOST_CHECK(slot.names == same.names);
            BOOST_CHECK_EQUAL(slot.attachment, same.attachment);
            BOOST_CHECK(slot.colour == same.colour && slot.dark == same.dark && slot.blend == same.blend);
        }
    }
    BOOST_REQUIRE_EQUAL(made.images.size(), wanted.images.size());
    for (std::size_t index = 0; index < wanted.images.size(); index++) {
        BOOST_CHECK_EQUAL(made.images[index].texture, wanted.images[index].texture);
        BOOST_CHECK(made.images[index].min == wanted.images[index].min && made.images[index].max == wanted.images[index].max);
    }
    BOOST_REQUIRE_EQUAL(made.attachments.size(), wanted.attachments.size());
    for (std::size_t index = 0; index < wanted.attachments.size(); index++) {
        checkRegions(made.attachments[index], wanted.attachments[index]);
    }
    BOOST_REQUIRE_EQUAL(made.skins.size(), 1U);
    BOOST_CHECK_EQUAL(made.skins.front().name, "default");
    BOOST_CHECK(made.skins.front().attachments == wanted.skins.front().attachments);
    BOOST_CHECK(made.skins.front().joints.empty() && made.events.empty() && made.constraints.empty());
}

/**
 * Each record's id gives its place in the rig, and the place gives the id.
 **/
BOOST_AUTO_TEST_CASE(a_record_and_its_place_find_each_other) {
    const Posed posed;
    const auto found = posed.translated();
    BOOST_REQUIRE(found.has_value());
    const flat::Setup& setup = posed.figure->setup();
    BOOST_CHECK((found->joints.ids() == std::vector<std::int64_t>{ posed.body->documentId(), posed.arm->documentId(), posed.tail->documentId() }));
    BOOST_CHECK((found->slots.ids() == std::vector<std::int64_t>{ setup.slots[0].id, setup.slots[1].id }));
    BOOST_CHECK((found->attachments.ids() == std::vector<std::int64_t>{ setup.attachments[0].id, setup.attachments[1].id, setup.attachments[2].id }));
    BOOST_CHECK((found->skins.ids() == std::vector<std::int64_t>{ setup.skins[0].id }));
    BOOST_CHECK((found->images.ids() == std::vector<std::int64_t>{ posed.atlas->parts[1].id, posed.atlas->parts[2].id, posed.atlas->parts[0].id }));
    for (const figure::Places* const places : { &found->joints, &found->slots, &found->attachments, &found->skins, &found->images }) {
        for (std::size_t place = 0; place < places->ids().size(); place++) {
            BOOST_CHECK(places->of(places->ids()[place]) == place);
        }
        BOOST_CHECK(!places->of(9000));
    }
}

/**
 * At any frame, the engine puts each joint of the pose where the evaluation has it, for each choice
 * of what is inherited, and the scene is as it was.
 **/
BOOST_AUTO_TEST_CASE(a_frame_is_posed_as_the_evaluation_has_it) {
    for (const flat::Inherit inherit : flat::INHERITS) {
        const Posed posed;
        flat::Pose changed = posed.arm->pose();
        changed.inherit = inherit;
        posed.arm->pose(changed);
        BOOST_REQUIRE(posed.scene->parent(posed.tail->id(), posed.arm->id()));
        posed.figure->translation(glm::vec3(5.0F, 6.0F, 7.0F));
        BOOST_REQUIRE(posed.scene->curve(posed.body->id(), "rotation", v3d::animation::Curve({ { .frame = 0.0F, .value = 0.0F }, { .frame = 20.0F, .value = 900.0F } })));
        const auto found = posed.translated();
        BOOST_REQUIRE(found.has_value());
        const v3d::editor::scene::Scene::Revision revision = posed.scene->revision();
        for (const float frame : { 0.0F, 7.5F, 20.0F }) {
            const v3d::editor::scene::evaluation::Evaluation evaluation = posed.scene->evaluate(frame);
            const rig::Pose pose = found->pose(*posed.scene, evaluation);
            std::vector<glm::mat3> worlds;
            rig::world(found->rig, pose, &worlds);
            BOOST_REQUIRE_EQUAL(worlds.size(), 3U);
            const std::vector<boost::shared_ptr<flat::Joint>> joints{ posed.body, posed.arm, posed.tail };
            for (std::size_t place = 0; place < worlds.size(); place++) {
                BOOST_TEST_CONTEXT(flat::name(inherit) << " frame " << frame << " joint " << place) {
                    const auto placed = evaluation.placed(joints[place]->id());
                    BOOST_REQUIRE(placed.flat.has_value());
                    BOOST_CHECK(placed.flat.value_or(v3d::editor::scene::evaluation::Placed::Flat{ .joint = glm::mat3(0.0F) }).joint == worlds[place]);
                }
            }
            BOOST_CHECK(pose.joints[1].inherit == inherit);
        }
        BOOST_CHECK(posed.scene->revision() == revision);
    }
}

/**
 * The slots of a pose are in their setup state, so the engine gives the parts it gives a rig
 * written by hand.
 **/
BOOST_AUTO_TEST_CASE(a_pose_shows_the_parts_of_the_rig_written_by_hand) {
    const Posed posed;
    const auto found = posed.translated();
    BOOST_REQUIRE(found.has_value());
    const rig::Rig wanted = byHand();
    rig::Pose pose = rig::rest(wanted);
    pose.joints[0].rotation = glm::radians(35.0F);
    pose.joints[1].rotation = glm::radians(350.0F);
    pose.joints[1].shear = glm::radians(glm::vec2(5.0F, 12.0F));
    std::vector<rig::Part> expected;
    rig::parts(wanted, pose, 0, &expected);
    std::vector<rig::Part> parts;
    rig::parts(found->rig, found->pose(*posed.scene, posed.scene->evaluate()), 0, &parts);
    BOOST_REQUIRE_EQUAL(expected.size(), 2U);
    BOOST_REQUIRE_EQUAL(parts.size(), 2U);
    for (std::size_t index = 0; index < parts.size(); index++) {
        BOOST_REQUIRE_EQUAL(parts[index].positions.size(), 4U);
        for (std::size_t corner = 0; corner < 4U; corner++) {
            BOOST_CHECK_SMALL(glm::distance(parts[index].positions[corner], expected[index].positions[corner]), 1e-5F);
        }
        BOOST_CHECK(parts[index].uvs == expected[index].uvs);
        BOOST_CHECK(parts[index].colour == expected[index].colour && parts[index].dark == expected[index].dark);
        BOOST_CHECK(parts[index].blend == expected[index].blend);
        BOOST_CHECK_EQUAL(parts[index].image, expected[index].image);
        BOOST_CHECK_EQUAL(parts[index].slot, expected[index].slot);
    }
}

/**
 * A clip names its end slot by its place, or none. A point turns in radians. A path has the length
 * of each of its curves as its joints rest, whatever the pose.
 **/
BOOST_AUTO_TEST_CASE(what_has_no_image_is_translated) {
    namespace command = v3d::editor::command::figure;
    const Posed posed;
    const auto done = [](const command::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    };
    const command::Change::Subject arm{ .scene = posed.scene, .figure = posed.figure, .slot = "arm", .region = "path" };
    const std::vector<glm::vec2> triangle{ { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 0.0F, 1.0F } };
    done(command::addClip(arm, { .points = triangle }, { .slot = "body", .outside = true }, "clip"));
    done(command::addClip(arm, { .points = triangle }, {}, "rest"));
    done(command::addBox(arm, { .points = triangle }, "box"));
    done(command::addPoint(arm, glm::vec2(2.0F, 3.0F), 400.0F, "point"));
    // a straight line
    done(command::addPath(arm, { .points = { triangle[0], triangle[1] }, .handles = { triangle[0], triangle[0], triangle[1], triangle[1] } },
        { .constantSpeed = false }, "path"));
    const auto check = [&posed](const std::vector<glm::vec2>& ends) {
        const auto found = posed.translated();
        BOOST_REQUIRE(found.has_value());
        const std::vector<rig::Attachment>& made = found->rig.attachments;
        BOOST_REQUIRE_EQUAL(made.size(), 8U);
        const auto& clip = std::get<rig::attachment::Clipping>(made[3]);
        BOOST_CHECK_EQUAL(clip.end, 1);
        BOOST_CHECK(clip.outside);
        BOOST_CHECK_EQUAL(clip.vertices.positions.size(), 3U);
        BOOST_CHECK_EQUAL(std::get<rig::attachment::Clipping>(made[4]).end, -1);
        BOOST_CHECK(!std::get<rig::attachment::Clipping>(made[4]).outside);
        BOOST_CHECK_EQUAL(std::get<rig::attachment::BoundingBox>(made[5]).vertices.positions.size(), 3U);
        const auto& point = std::get<rig::attachment::Point>(made[6]);
        BOOST_CHECK(point.translation == glm::vec2(2.0F, 3.0F));
        BOOST_CHECK_EQUAL(point.rotation, glm::radians(400.0F));
        const auto& path = std::get<rig::attachment::Path>(made[7]);
        BOOST_CHECK(!path.closed);
        BOOST_CHECK(!path.constantSpeed);
        BOOST_REQUIRE_EQUAL(path.vertices.positions.size(), 6U);
        BOOST_REQUIRE_EQUAL(path.lengths.size(), 1U);
        std::vector<glm::mat3> rest;
        rig::world(found->rig, rig::rest(found->rig), &rest);
        const auto stood = [&rest](const glm::vec2& at) { return glm::vec2(rest[1] * glm::vec3(at, 1.0F)); };
        BOOST_CHECK_CLOSE(path.lengths.front(), glm::distance(stood(ends[0]), stood(ends[1])), 0.1F);
    };
    check({ triangle[0], triangle[1] });
    posed.arm->pose({ .own = { .scale = glm::vec2(3.0F) }, .rest = posed.arm->pose().rest, .inherit = posed.arm->pose().inherit });
    check({ triangle[0], triangle[1] });
}

/**
 * Two attachments of one slot share a name when they are in two skins. The slot has the name once,
 * and each skin gives it another attachment. A slot that shows nothing shows none of its names.
 **/
BOOST_AUTO_TEST_CASE(each_skin_gives_a_name_its_own_attachment) {
    const Posed posed;
    flat::Setup setup = posed.figure->setup();
    const std::int64_t next = posed.scene->nextDocumentId();
    posed.scene->nextDocumentId(next + 2);
    setup.attachments.push_back({ .id = next, .name = "fist", .slot = setup.slots[0].id, .shape = flat::Region{ .images = { posed.atlas->parts[1].id } } });
    setup.skins.push_back({ .id = next + 1, .name = "armoured", .attachments = { next }, .joints = { setup.slots[0].joint } });
    setup.worn = next + 1;
    setup.slots[0].shows = "fist";
    setup.slots[1].shows.clear();
    BOOST_REQUIRE(posed.scene->setup(posed.figure->id(), setup).has_value());
    const auto found = posed.translated();
    BOOST_REQUIRE(found.has_value());
    BOOST_CHECK((found->rig.slots[0].names == std::vector<std::string>{ "wave", "fist" }));
    BOOST_CHECK_EQUAL(found->rig.slots[0].attachment, 1);
    BOOST_CHECK_EQUAL(found->rig.slots[1].attachment, -1);
    BOOST_REQUIRE_EQUAL(found->rig.skins.size(), 2U);
    BOOST_CHECK_EQUAL(found->rig.skins[0].attachments.at({ 0, 1 }), 2U);
    BOOST_CHECK_EQUAL(found->rig.skins[1].attachments.at({ 0, 1 }), 3U);
    BOOST_CHECK_EQUAL(found->rig.skins[1].attachments.size(), 1U);
    BOOST_CHECK(found->rig.skins[0].joints.empty());
    BOOST_CHECK((found->rig.skins[1].joints == std::vector<std::uint16_t>{ found->rig.slots[0].joint }));
    BOOST_CHECK_EQUAL(found->skin(setup), 1U);
    setup.worn = 0;
    BOOST_CHECK_EQUAL(found->skin(setup), 0U);
}

/**
 * A joint taken from the scene after its rig was made is at its rest there.
 **/
BOOST_AUTO_TEST_CASE(a_joint_that_has_gone_is_at_its_rest) {
    const Posed posed;
    const auto found = posed.translated();
    BOOST_REQUIRE(found.has_value());
    posed.scene->remove(posed.arm->id());
    const rig::Pose pose = found->pose(*posed.scene, posed.scene->evaluate());
    BOOST_REQUIRE_EQUAL(pose.joints.size(), 3U);
    BOOST_CHECK_EQUAL(pose.joints[1].rotation, found->rig.joints[1].rotation);
    BOOST_CHECK(pose.joints[0].rotation != found->rig.joints[0].rotation);
}

/**
 * There is no rig of a figure whose records name what is not there, or that has more of something
 * than the engine can number. The failure says which.
 **/
BOOST_AUTO_TEST_CASE(a_figure_with_no_rig_says_why) {
    const Posed posed;
    const auto why = [](const figure::Source& source) {
        const auto made = figure::Translation::of(source);
        return made.has_value() ? std::string() : made.error().reason;
    };
    const figure::Source whole = figure::Source::of(*posed.scene, *posed.figure);
    BOOST_CHECK_EQUAL(why(whole), "");

    figure::Source source = whole;
    source.setup.slots[1].joint = 9000;
    BOOST_CHECK_EQUAL(why(source), "the slot 'body' stands on a joint that is not in the figure");
    source = whole;
    source.images.pop_back();
    BOOST_CHECK_EQUAL(why(source), "the attachment 'wave' shows an image that is not in the scene");
    source = whole;
    source.setup.attachments[0].slot = 9000;
    BOOST_CHECK_EQUAL(why(source), "the attachment 'torso' is on no slot of the figure");

    source = { .name = "crowd" };
    for (std::int64_t id = 1; id <= 65536; id++) {
        source.joints.push_back({ .id = id, .parent = id - 1 });
    }
    const auto most = figure::Translation::of(source);
    BOOST_REQUIRE(most.has_value());
    BOOST_CHECK_EQUAL(most->rig.joints.back().parent, 65534);
    source.joints.push_back({ .id = 65537 });
    BOOST_CHECK_EQUAL(why(source), "the figure 'crowd' has more joints or slots than the engine can number");

    // a figure that is not in the scene has no joints for its slots
    posed.scene->remove(posed.figure->id());
    BOOST_CHECK(!posed.translated().has_value());
}

/**
 * A mesh gives the engine its points in order, one for each UV a point has, with v running down.
 * Its faces stay in order, and one of more than three sides becomes triangles. A linked mesh names
 * its source by place, though it comes before it.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_is_translated_with_its_seams) {
    const Puppet puppet;
    // a square and a triangle that share an edge, where the point at 1, 0 has a UV for each
    v3d::brep::build::Polygons polygons;
    polygons.points = { glm::vec3(0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(2.0F, 0.0F, 0.0F) };
    polygons.counts = { 4, 3 };
    polygons.indices = { 0, 1, 2, 3, 1, 4, 2 };
    const std::vector<glm::vec2> uvs{ { 0.0F, 0.0F }, { 0.5F, 0.0F }, { 0.5F, 1.0F }, { 0.0F, 1.0F }, { 0.75F, 0.0F }, { 1.0F, 0.0F }, { 0.5F, 1.0F } };
    polygons.corners.push_back({ .name = std::string(v3d::brep::Attributes::UV), .domain = v3d::brep::Domain::Corner, .type = v3d::brep::Type::Uv, .values = uvs });
    const auto built = v3d::brep::build::mesh(polygons, { .winding = v3d::brep::build::Winding::CounterClockwise });
    BOOST_REQUIRE_MESSAGE(built.has_value(), (built ? std::string() : built.error().reason));

    flat::Setup setup = puppet.figure->setup();
    const std::vector<std::int64_t> images = setup.attachments[0].images();
    setup.attachments[1].shape = flat::Mesh{ .geometry = built->mesh, .colour = glm::vec4(0.5F), .images = images };
    setup.attachments[0].shape = flat::LinkedMesh{ .source = setup.attachments[1].id, .colour = glm::vec4(0.25F), .images = images };
    const auto taken = puppet.scene->setup(puppet.figure->id(), setup);
    BOOST_REQUIRE_MESSAGE(taken.has_value(), (taken ? std::string() : taken.error().reason));

    const auto found = figure::Translation::of(figure::Source::of(*puppet.scene, *puppet.figure));
    BOOST_REQUIRE(found.has_value());
    const auto& linked = std::get<rig::attachment::LinkedMesh>(found->rig.attachments[0]);
    BOOST_CHECK_EQUAL(linked.source, 1U);
    BOOST_CHECK(linked.colour == glm::vec4(0.25F));
    const auto& mesh = std::get<rig::attachment::Mesh>(found->rig.attachments[1]);
    BOOST_CHECK(mesh.colour == glm::vec4(0.5F));
    BOOST_CHECK_EQUAL(mesh.images.images.size(), 1U);
    BOOST_CHECK(mesh.vertices.influences.empty() && mesh.vertices.binds.empty());
    BOOST_CHECK(mesh.uvs == (std::vector<glm::vec2>{ { 0.0F, 1.0F }, { 0.5F, 1.0F }, { 0.75F, 1.0F }, { 0.5F, 0.0F }, { 0.0F, 0.0F }, { 1.0F, 1.0F } }));
    BOOST_REQUIRE_EQUAL(mesh.vertices.positions.size(), 6U);
    BOOST_CHECK(mesh.vertices.positions[1] == mesh.vertices.positions[2]);
    BOOST_REQUIRE_EQUAL(mesh.triangles.size(), 9U);
    // the last face is the last triangle, and has the point of its own UV
    std::vector<std::uint16_t> last(mesh.triangles.end() - 3, mesh.triangles.end());
    std::ranges::sort(last);
    BOOST_CHECK(last == (std::vector<std::uint16_t>{ 2, 3, 5 }));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
