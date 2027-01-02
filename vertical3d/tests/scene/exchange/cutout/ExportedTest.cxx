/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/gltf/tests/SameRig.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Scene.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Skins.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/command/Import.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/exchange/Baking.h>
#include <vertical3d/src/scene/exchange/cutout/Exported.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/figure/Source.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/tests/support/Figures.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <iterator>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace scene = v3d::editor::scene;
namespace change = v3d::editor::command::figure;
namespace flat = scene::item::flat;
namespace rig = v3d::animation::rig;
namespace interchange = v3d::interchange;
using scene::exchange::Baking;
using scene::exchange::Export;
using scene::figure::Translation;

/** The frames the cases compare, which are those read_exports.py records and some between keys. **/
constexpr std::array<float, 6> FRAMES{ 0.0F, 5.0F, 13.0F, 18.0F, 24.0F, 30.0F };

/**
 * A figure made as an artist does. Its joints rest away from each other, and the forearm does not
 * take the arm's scale. The arm's slot shows a strip bound to two joints, away from their rest, and
 * a second skin has a mesh linked to it. Each joint has keys, one a turn and a half.
 **/
struct Made : v3d::editor::test::Puppet {
    Made() : forearm(joint("forearm", arm)) {
        figure->lit(true);
        figure->translation(glm::vec3(3.0F, 1.0F, -2.0F));
        body->pose({ .rest = { .translation = glm::vec2(1.0F, 2.0F), .rotation = 15.0F, .scale = glm::vec2(1.5F, 1.25F) } });
        arm->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F), .rotation = -30.0F } });
        arm->length(1.0F);
        forearm->pose({ .own = { .rotation = 25.0F }, .rest = { .translation = glm::vec2(1.0F, 0.0F), .shear = glm::vec2(0.0F, 10.0F) }, .inherit = flat::Inherit::NoScale });

        change::Tracing strip;
        for (std::uint32_t column = 0; column < 5; column++) {
            const float x = static_cast<float>(column) * 0.5F;
            strip.points.insert(strip.points.end(), { glm::vec2(x, -0.25F), glm::vec2(x, 0.25F) });
            strip.uvs.insert(strip.uvs.end(), { glm::vec2(x * 0.5F, 0.0F), glm::vec2(x * 0.5F, 1.0F) });
            if (column > 0) {
                const std::uint32_t at = column * 2;
                strip.triangles.insert(strip.triangles.end(), { at - 2, at, at + 1, at - 2, at + 1, at - 1 });
            }
        }
        run(change::makeMesh(subject("arm", "wave"), strip));
        run(change::bindRegion(subject("arm", "wave"), { arm, forearm }));
        // each point follows one joint, as in the file that Blender's record was made from
        run(change::weighRegion(subject("arm", "wave"), { .points = { 0, 1, 2, 3, 4 }, .joint = arm }));
        run(change::weighRegion(subject("arm", "wave"), { .points = { 5, 6, 7, 8, 9 }, .joint = forearm }));
        forearm->pose({ .rest = forearm->pose().rest, .inherit = flat::Inherit::NoScale });
        run(change::addSkin(subject("", ""), "winter"));
        run(change::linkMesh(subject("arm", "wave"), {}, { .slot = "arm", .name = "wave", .skin = "winter" }));

        const auto key = [](float frame, float value) {
            return v3d::animation::Curve::Key{ .frame = frame, .value = value, .interpolation = v3d::animation::Curve::Interpolation::Linear };
        };
        BOOST_REQUIRE(scene->curve(body->id(), "rotation", v3d::animation::Curve({ key(0.0F, 0.0F), key(24.0F, 540.0F) })));
        BOOST_REQUIRE(scene->curve(body->id(), "translation.x", v3d::animation::Curve({ key(0.0F, 0.0F), key(18.0F, 2.0F) })));
        const v3d::animation::Curve::Key leaves{ .frame = 0.0F, .value = 0.0F, .interpolation = v3d::animation::Curve::Interpolation::Bezier, .out = 6.0F, .automatic = false };
        const v3d::animation::Curve::Key arrives{ .frame = 24.0F, .value = -45.0F, .interpolation = v3d::animation::Curve::Interpolation::Bezier, .in = 1.0F, .automatic = false };
        BOOST_REQUIRE(scene->curve(arm->id(), "rotation", v3d::animation::Curve({ leaves, arrives })));
        BOOST_REQUIRE(scene->curve(arm->id(), "scale.y", v3d::animation::Curve({ key(0.0F, 1.0F), key(24.0F, 0.5F) })));
        BOOST_REQUIRE(scene->curve(forearm->id(), "shear.x", v3d::animation::Curve({ key(0.0F, 0.0F), key(24.0F, 30.0F) })));
    }

    change::Change::Subject subject(const std::string& slot, const std::string& region) const {
        return { .scene = scene, .figure = figure, .slot = slot, .region = region };
    }

    static void run(const change::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    /** The image every part shows, whatever path the scene names it by. **/
    static std::string located(const std::string& /*path*/) {
        return (boost::filesystem::path(V3D_INTERCHANGE_DATA) / "textures" / "base.png").generic_string();
    }

    Export exported(Baking::Motion motion = Baking::Motion::Targets) const {
        return scene::exchange::exportScene(*scene, { .motion = motion }, located);
    }

    boost::shared_ptr<flat::Joint> forearm;
};

Translation translationOf(const scene::Scene& held, const flat::Figure& figure) {
    const std::expected<Translation, v3d::type::Failure> made = Translation::of(scene::figure::Source::of(held, figure));
    BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
    return *made;
}

/** The parts of a figure at a frame, as a view draws them in a skin. **/
std::vector<rig::Part> partsAt(const scene::Scene& held, const flat::Figure& figure, float frame, std::size_t skin) {
    const Translation made = translationOf(held, figure);
    std::vector<rig::Part> parts;
    rig::parts(made.rig, made.pose(held, held.evaluate(frame)), skin, &parts);
    return parts;
}

/** Check that parts are drawn alike, but for rounding. **/
void sameParts(const std::vector<rig::Part>& found, const std::vector<rig::Part>& wanted) {
    BOOST_REQUIRE_EQUAL(found.size(), wanted.size());
    for (std::size_t each = 0; each < wanted.size(); each++) {
        BOOST_TEST_CONTEXT("part " << each) {
            BOOST_CHECK_EQUAL(found[each].slot, wanted[each].slot);
            BOOST_CHECK(found[each].blend == wanted[each].blend);
            fixtures::same(found[each].colour, wanted[each].colour);
            BOOST_CHECK(found[each].indices == wanted[each].indices);
            fixtures::same(found[each].uvs, wanted[each].uvs);
            fixtures::same(found[each].positions, wanted[each].positions);
        }
    }
}

/** What an exported scene is once it is written to a file and read again. **/
interchange::Scene through(const Export& exported, const std::string& file) {
    boost::filesystem::create_directories("written");
    const auto written = interchange::gltf::write(exported.scene, "written/" + file);
    BOOST_REQUIRE_MESSAGE(written.has_value(), (written ? std::string() : written.error().describe()));
    BOOST_CHECK_MESSAGE(written->empty(), (written->empty() ? std::string() : written->front()));
    const interchange::Read read = interchange::gltf::read("written/" + file, {});
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().describe()));
    BOOST_REQUIRE_EQUAL(read->scene.figures.size(), exported.scene.figures.size());
    return read->scene;
}

/** A file's scene as the editor's, as an import puts it into an empty one. **/
boost::shared_ptr<scene::Scene> imported(const interchange::Scene& file) {
    const boost::shared_ptr<scene::Scene> made = boost::make_shared<scene::Scene>();
    const scene::exchange::Import read =
        scene::exchange::importScene(file, { .rate = made->timeline().rate, .measure = [](const std::string& /*texture*/) { return glm::uvec2(64U, 32U); } });
    const auto command = v3d::editor::command::Import::make(made, read, "file",
        boost::make_shared<v3d::editor::store::Project>(boost::make_shared<v3d::log::Logger>(), boost::filesystem::temp_directory_path() / "v3d_exported_none"));
    BOOST_REQUIRE_MESSAGE(command.has_value(), (command ? std::string() : command.error().reason));
    (*command)->redo();
    return made;
}

boost::shared_ptr<flat::Figure> figureIn(const scene::Scene& held, const std::string& name) {
    const boost::shared_ptr<flat::Figure> found = scene::item::as<flat::Figure>(held.named(name));
    BOOST_REQUIRE_MESSAGE(found, name << " is no figure");
    return found;
}

/**
 * Check each part of a figure in its default skin against the points Blender showed of the object
 * its attachment became, at the frames that were recorded. Blender played 24 of them a second.
 **/
void asBlenderHas(const std::string& record, const scene::Scene& held, const flat::Figure& figure) {
    std::ifstream stream("fixtures/" + record);
    const std::string text{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    BOOST_REQUIRE_MESSAGE(!text.empty(), record);
    const boost::json::value read = boost::json::parse(text);
    const boost::json::object& objects = read.at("blender_skins.glb").as_object();
    const rig::Rig rigged = translationOf(held, figure).rig;
    for (const int frame : { 0, 18, 24 }) {
        const float at = static_cast<float>(frame) / 24.0F * held.timeline().rate;
        const glm::mat4 stands = held.evaluate(at).placed(figure.id()).world;
        const std::vector<rig::Part> parts = partsAt(held, figure, at, 0);
        BOOST_CHECK(!parts.empty());
        for (const rig::Part& part : parts) {
            const rig::Slot& slot = rigged.slots[part.slot];
            const std::string& name = slot.names[static_cast<std::size_t>(slot.attachment)];
            BOOST_TEST_CONTEXT(name << " at frame " << frame) {
                BOOST_REQUIRE(objects.contains(name));
                const boost::json::array& points = objects.at(name).at("points").at(std::to_string(frame)).as_array();
                BOOST_CHECK_EQUAL(points.size(), part.positions.size());
                for (const glm::vec2& position : part.positions) {
                    const glm::vec3 wanted(stands * glm::vec4(position, 0.0F, 1.0F));
                    BOOST_CHECK_MESSAGE(std::ranges::any_of(points, [&wanted](const boost::json::value& each) {
                        const glm::vec3 point(each.at(0).to_number<float>(), each.at(1).to_number<float>(), each.at(2).to_number<float>());
                        return glm::distance(point, wanted) < 1e-3F;
                    }), "no point at " << wanted.x << ", " << wanted.y << ", " << wanted.z);
                }
            }
        }
    }
}

/** Whether a channel of a figure's one clip keys a part of a joint, and which. **/
const rig::Clip::JointChannel* channelOf(const interchange::figure::Figure& figure, std::size_t joint, rig::Clip::JointChannel::Path path) {
    BOOST_REQUIRE_EQUAL(figure.clips.size(), 1U);
    const auto found = std::ranges::find_if(figure.clips.front().joints,
        [joint, path](const rig::Clip::JointChannel& each) { return each.joint == joint && each.path == path; });
    return found == figure.clips.front().joints.end() ? nullptr : &*found;
}

BOOST_AUTO_TEST_SUITE(export_figures_test)

/**
 * A figure is the rig its translation makes, beside the scene's other items, and nothing of it is
 * left out. A file gives it back, and an import of the file gives the same figure, which moves the
 * same. That one exports to the same rig again.
 **/
BOOST_FIXTURE_TEST_CASE(a_figure_comes_back_through_a_file, Made) {
    const boost::shared_ptr<scene::item::Group> hat = boost::make_shared<scene::item::Group>();
    hat->name("hat");
    scene->add(hat);
    BOOST_REQUIRE(scene->parent(hat->id(), forearm->id()));

    const Export exported = this->exported();
    BOOST_CHECK_MESSAGE(exported.notes.empty(), (exported.notes.empty() ? std::string() : exported.notes.front()));
    BOOST_CHECK_EQUAL(exported.scene.nodes.size(), 5U);
    // the clip alone has the joints' keys
    BOOST_CHECK(exported.scene.channels.empty());
    const interchange::Scene file = through(exported, "puppet.glb");
    const rig::Rig wanted = translationOf(*scene, *figure).rig;
    fixtures::sameRig(file.figures.front().rig, wanted);
    BOOST_REQUIRE_EQUAL(file.figures.front().clips.size(), 1U);
    BOOST_CHECK_EQUAL(file.figures.front().clips.front().name, scene::exchange::cutout::Exported::CLIP);

    const boost::shared_ptr<scene::Scene> again = imported(file);
    const boost::shared_ptr<flat::Figure> back = figureIn(*again, "Figure");
    BOOST_CHECK(back->lit());
    BOOST_CHECK(back->translation() == figure->translation());
    BOOST_REQUIRE(again->named("hat"));
    BOOST_CHECK(again->parent(again->named("hat")->id()) == again->named("forearm"));
    fixtures::sameRig(translationOf(*again, *back).rig, wanted);
    for (const float frame : FRAMES) {
        for (const std::size_t skin : { std::size_t(0), std::size_t(1) }) {
            BOOST_TEST_CONTEXT("frame " << frame << " in skin " << skin) {
                sameParts(partsAt(*again, *back, frame, skin), partsAt(*scene, *figure, frame, skin));
            }
        }
    }

    const interchange::Scene twice = through(scene::exchange::exportScene(*again, { .motion = Baking::Motion::Targets }, Made::located), "puppet_again.glb");
    fixtures::sameRig(twice.figures.front().rig, file.figures.front().rig);
    fixtures::sameClip(twice.figures.front().rig, twice.figures.front().clips.front(), file.figures.front().rig, file.figures.front().clips.front());
}

/**
 * A joint's keys are measured in its parent's space, in the rig's units. An angle is one number,
 * so its keys are the curve's own however far it turns.
 **/
BOOST_FIXTURE_TEST_CASE(keys_are_measured_from_the_parent, Made) {
    using Path = rig::Clip::JointChannel::Path;
    const Export exported = this->exported();
    BOOST_REQUIRE_EQUAL(exported.scene.figures.size(), 1U);
    const interchange::figure::Figure& made = exported.scene.figures.front();
    const rig::Clip::JointChannel* const turn = channelOf(made, 0, Path::Rotation);
    BOOST_REQUIRE(turn);
    BOOST_REQUIRE_EQUAL(turn->keys.values.size(), 2U);
    BOOST_CHECK_CLOSE(turn->keys.values[1].x, glm::radians(555.0F), 1e-3F);
    BOOST_CHECK_CLOSE(turn->keys.times[1], 24.0F / scene->timeline().rate, 1e-3F);
    const rig::Clip::JointChannel* const place = channelOf(made, 0, Path::Translation);
    BOOST_REQUIRE(place);
    BOOST_CHECK(place->keys.values.back() == glm::vec2(3.0F, 2.0F));
    // a Bezier curve is a cubic spline, with its slopes in radians a second
    const rig::Clip::JointChannel* const swing = channelOf(made, 1, Path::Rotation);
    BOOST_REQUIRE(swing);
    BOOST_REQUIRE_EQUAL(swing->keys.values.size(), 6U);
    BOOST_CHECK_CLOSE(swing->keys.values[2].x, glm::radians(6.0F) * scene->timeline().rate, 1e-2F);
    BOOST_CHECK(!channelOf(made, 1, Path::Translation));
    BOOST_CHECK(channelOf(made, 2, Path::Shear));
    // the node stands at the setup pose
    BOOST_CHECK(exported.scene.nodes[made.joints[0]].placement.position == glm::vec3(1.0F, 2.0F, 0.0F));
}

/**
 * A part of a joint that is posed and has no curve has one key, so the clip shows the pose. Keys
 * before frame 0 are left out, and what is after it plays as it did.
 **/
BOOST_AUTO_TEST_CASE(a_pose_and_early_keys_are_kept) {
    using Path = rig::Clip::JointChannel::Path;
    const v3d::editor::test::Puppet puppet;
    puppet.body->pose({ .own = { .rotation = 40.0F, .scale = glm::vec2(1.0F, 0.0F) }, .rest = { .rotation = 5.0F } });
    BOOST_REQUIRE(puppet.scene->curve(puppet.arm->id(), "translation.x", v3d::animation::Curve({ { .frame = -12.0F, .value = 0.0F }, { .frame = 12.0F, .value = 4.0F } })));
    BOOST_REQUIRE(puppet.scene->curve(puppet.arm->id(), "rotation", v3d::animation::Curve({ { .frame = -12.0F, .value = 0.0F }, { .frame = -6.0F, .value = 90.0F } })));
    const Export exported = scene::exchange::exportScene(*puppet.scene, { .motion = Baking::Motion::Targets }, Made::located);
    const interchange::Scene file = through(exported, "puppet_posed.glb");
    const interchange::figure::Figure& made = file.figures.front();
    BOOST_CHECK_CLOSE(made.rig.joints[0].rotation, glm::radians(5.0F), 1e-3F);
    const rig::Clip::JointChannel* const turn = channelOf(made, 0, Path::Rotation);
    BOOST_REQUIRE(turn);
    BOOST_REQUIRE_EQUAL(turn->keys.values.size(), 1U);
    BOOST_CHECK_EQUAL(turn->keys.times[0], 0.0F);
    BOOST_CHECK_CLOSE(turn->keys.values[0].x, glm::radians(45.0F), 1e-3F);
    BOOST_CHECK(channelOf(made, 0, Path::Scale));
    BOOST_CHECK(!channelOf(made, 0, Path::Translation));
    for (const float frame : { 0.0F, 6.0F, 12.0F, 20.0F }) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            rig::Pose pose = rig::rest(made.rig);
            rig::sample(made.rig, made.clips.front(), frame / puppet.scene->timeline().rate, &pose);
            const Translation translation = translationOf(*puppet.scene, *puppet.figure);
            fixtures::samePose(pose, translation.pose(*puppet.scene, puppet.scene->evaluate(frame)));
        }
    }
}

/**
 * A figure with nothing keyed or posed has no clip. One with no joints is a group, and the skin a
 * figure wears is not written, each with a note.
 **/
BOOST_AUTO_TEST_CASE(what_a_file_cannot_say_is_noted) {
    const v3d::editor::test::Puppet puppet;
    BOOST_CHECK(scene::exchange::exportScene(*puppet.scene, { .motion = Baking::Motion::Targets }, Made::located).scene.figures.front().clips.empty());
    const boost::shared_ptr<flat::Figure> empty = boost::make_shared<flat::Figure>();
    empty->name("empty");
    puppet.scene->add(empty);
    const change::Change::Subject subject{ .scene = puppet.scene, .figure = puppet.figure };
    Made::run(change::addSkin(subject, "winter"));
    Made::run(change::wearSkin({ .scene = puppet.scene, .figure = puppet.figure, .skin = "winter" }));
    const Export exported = scene::exchange::exportScene(*puppet.scene, { .motion = Baking::Motion::Targets }, Made::located);
    BOOST_CHECK_EQUAL(exported.scene.figures.size(), 1U);
    BOOST_REQUIRE_EQUAL(exported.notes.size(), 2U);
    BOOST_CHECK(exported.notes[0].starts_with("figure Figure wears the skin winter"));
    BOOST_CHECK_EQUAL(exported.notes[1], "figure empty is written as a group, since it has no joints");
}

/**
 * A figure hidden in the views is written hidden, as any item is, and comes back so. Two figures
 * keep their own joints, one of them beneath a joint of the other.
 **/
BOOST_FIXTURE_TEST_CASE(figures_are_hidden_and_nested_as_items_are, Made) {
    const boost::shared_ptr<flat::Figure> small = boost::make_shared<flat::Figure>();
    small->name("small");
    const boost::shared_ptr<flat::Joint> root = joint("root", small);
    BOOST_REQUIRE(scene->parent(small->id(), arm->id()));
    root->pose({ .rest = { .translation = glm::vec2(0.0F, 0.5F) } });
    BOOST_REQUIRE(scene->curve(root->id(), "rotation", v3d::animation::Curve({ { .frame = 0.0F, .value = 0.0F }, { .frame = 24.0F, .value = 90.0F } })));
    figure->shown({ .views = false, .renders = true });
    const interchange::Scene file = through(exported(), "puppet_nested.glb");
    BOOST_REQUIRE_EQUAL(file.figures.size(), 2U);
    BOOST_CHECK_EQUAL(file.figures[1].rig.joints.size(), 1U);
    BOOST_CHECK_EQUAL(file.figures[0].rig.joints.size(), 3U);
    const boost::shared_ptr<scene::Scene> again = imported(file);
    BOOST_CHECK(!figureIn(*again, "Figure")->shown().views);
    BOOST_CHECK(figureIn(*again, "small")->shown().views);
    BOOST_CHECK(again->parent(figureIn(*again, "small")->id()) == again->named("arm"));
    BOOST_CHECK(again->parent(again->named("root")->id()) == figureIn(*again, "small"));
}

/**
 * A format with no rigs is given a figure's joints as nodes that its channels move, and its parts
 * as meshes, with a note.
 **/
BOOST_FIXTURE_TEST_CASE(a_format_without_rigs_has_the_joints, Made) {
    const Export exported = this->exported(Baking::Motion::Points);
    BOOST_CHECK(exported.scene.figures.empty());
    BOOST_CHECK(!exported.scene.channels.empty());
    BOOST_CHECK(std::ranges::any_of(exported.notes, [](const std::string& note) { return note.contains("figure Figure is written as a mesh for each part it shows"); }));
}

/**
 * Blender shows a figure made in the editor where the editor has it, though a joint turns a turn
 * and a half. blender_puppet.json is what read_exports.py recorded of written/blender_puppet.glb,
 * from a directory that held it as blender_skins.glb. A copy of the script writes the record beside
 * itself.
 *
 * Blender plays a node's rotation, scale and place alone, so the figure here has no shear and each
 * joint inherits all of its parent. Its scales are even. It turns between two keys along a path of
 * its own, so a frame that is recorded has a key of each turn.
 **/
BOOST_FIXTURE_TEST_CASE(blender_shows_a_figure_of_the_editor, Made) {
    body->pose({ .rest = { .translation = glm::vec2(1.0F, 2.0F), .rotation = 15.0F, .scale = glm::vec2(1.5F) } });
    forearm->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F) } });
    BOOST_REQUIRE(scene->curve(arm->id(), "scale.y", v3d::animation::Curve()));
    BOOST_REQUIRE(scene->curve(forearm->id(), "shear.x", v3d::animation::Curve()));
    BOOST_REQUIRE(scene->curve(forearm->id(), "rotation", v3d::animation::Curve({ { .frame = 0.0F, .value = 0.0F }, { .frame = 18.0F, .value = 50.0F },
        { .frame = 24.0F, .value = 60.0F } })));
    BOOST_REQUIRE(scene->curve(arm->id(), "rotation", v3d::animation::Curve({ { .frame = 0.0F, .value = 0.0F }, { .frame = 18.0F, .value = -40.0F },
        { .frame = 24.0F, .value = -45.0F } })));
    std::ignore = through(exported(), "blender_puppet.glb");
    asBlenderHas("blender_puppet.json", *scene, *figure);
}

/**
 * Blender shows the export of a fixture it made where the editor has the import. The export is
 * written/figure.glb, which the document's cases write, and blender_figure.json is recorded as the
 * other is.
 **/
BOOST_AUTO_TEST_CASE(blender_shows_an_imported_figure) {
    const interchange::Read file = interchange::gltf::read((boost::filesystem::path(V3D_RIG_DATA) / "figure.glb").string(), {});
    BOOST_REQUIRE_MESSAGE(file.has_value(), (file ? std::string() : file.error().describe()));
    const boost::shared_ptr<scene::Scene> held = imported(file->scene);
    asBlenderHas("blender_figure.json", *held, *figureIn(*held, "figure"));
}

/**
 * A figure made in Blender is edited and goes back to Blender. The editor poses and keys it, puts
 * its back slot in front, and gives it a skin with a mesh of its own. A file holds all of that, and
 * Blender shows its parts where the editor has them. blender_edited.json is recorded of
 * written/blender_edited.glb as blender_puppet.json is of its file.
 *
 * Covers the base: 6eaadff04 exports figures. Checked by leaving the keys of the joints out of the
 * export, and by writing the slots in the reverse order, each of which fails this case.
 **/
BOOST_AUTO_TEST_CASE(a_figure_of_blender_is_edited_and_goes_back) {
    const interchange::Read read = interchange::gltf::read((boost::filesystem::path(V3D_RIG_DATA) / "figure.glb").string(), {});
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().describe()));
    const boost::shared_ptr<scene::Scene> held = imported(read->scene);
    const boost::shared_ptr<flat::Figure> figure = figureIn(*held, "figure");
    const auto jointIn = [&held](const std::string& name) {
        const boost::shared_ptr<flat::Joint> joint = scene::item::as<flat::Joint>(held->named(name));
        BOOST_REQUIRE_MESSAGE(joint, name);
        return joint;
    };

    // the head is posed with its keys taken away, and the far arm keyed on each frame that is
    // recorded
    const boost::shared_ptr<flat::Joint> head = jointIn("head");
    BOOST_REQUIRE(held->curve(head->id(), "rotation", v3d::animation::Curve()));
    head->pose({ .own = { .rotation = 25.0F }, .rest = head->pose().rest, .inherit = head->pose().inherit });
    BOOST_REQUIRE(held->curve(jointIn("farUpper")->id(), "rotation", v3d::animation::Curve({ { .frame = 0.0F, .value = 10.0F }, { .frame = 18.0F, .value = -50.0F },
        { .frame = 24.0F, .value = -35.0F } })));
    Made::run(change::reorderSlot({ .scene = held, .figure = figure, .slot = "body" }, figure->setup().slots.size() - 1));
    Made::run(change::addSkin({ .scene = held, .figure = figure }, "winter"));
    Made::run(change::linkMesh({ .scene = held, .figure = figure, .slot = "sleeve", .region = "sleeve" }, {}, { .slot = "sleeve", .name = "sleeve", .skin = "winter" }));

    const interchange::Scene file = through(scene::exchange::exportScene(*held, { .motion = Baking::Motion::Targets }, Made::located), "blender_edited.glb");
    const rig::Rig& written = file.figures.front().rig;
    BOOST_CHECK_EQUAL(written.slots.front().name, "head");
    BOOST_CHECK_EQUAL(written.slots.back().name, "body");
    BOOST_REQUIRE_EQUAL(written.skins.size(), 3U);
    BOOST_CHECK_EQUAL(written.skins.back().name, "winter");
    const boost::shared_ptr<scene::Scene> again = imported(file);
    const boost::shared_ptr<flat::Figure> back = figureIn(*again, "figure");
    for (const float frame : FRAMES) {
        for (std::size_t skin = 0; skin < written.skins.size(); skin++) {
            BOOST_TEST_CONTEXT("frame " << frame << " in skin " << written.skins[skin].name) {
                sameParts(partsAt(*again, *back, frame, skin), partsAt(*held, *figure, frame, skin));
            }
        }
    }
    asBlenderHas("blender_edited.json", *held, *figure);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
