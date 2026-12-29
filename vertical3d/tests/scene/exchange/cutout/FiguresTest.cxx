/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Channel.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/asset/Manager.h>
#include <api/asset/media/kind/Rig.h>
#include <api/asset/media/Loaders.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Scene.h>
#include <api/log/Logger.h>
#include <vertical3d/src/command/Import.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/figure/Source.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/image/Area.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/tests/support/Look.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

namespace {

namespace scene = v3d::editor::scene;
namespace flat = scene::item::flat;
namespace rig = v3d::animation::rig;
namespace interchange = v3d::interchange;
using v3d::editor::test::look;

constexpr float RATE = 24.0F;

/** The size every image of a case is said to have. Those of the fixtures have it. **/
constexpr glm::uvec2 SIZE(64U);

/**
 * A file's scene put into the editor's, as an import does it.
 **/
struct Bench {
    explicit Bench(const interchange::Scene& file, const std::string& clip = "", double metres = 1.0) :
        made(scene::exchange::importScene(file, { .rate = RATE, .metres = metres, .clip = clip, .measure = [](const std::string& /*texture*/) { return SIZE; } })) {
        BOOST_REQUIRE(!made.figures.empty());
        again();
    }

    /** Import it, once more if it has been. **/
    boost::shared_ptr<v3d::editor::command::Import> again() {
        const auto command = v3d::editor::command::Import::make(held, made, "file",
            boost::make_shared<v3d::editor::store::Project>(boost::make_shared<v3d::log::Logger>(), boost::filesystem::temp_directory_path() / "v3d_cutout_none"));
        BOOST_REQUIRE_MESSAGE(command.has_value(), (command ? std::string() : command.error().reason));
        (*command)->redo();
        return *command;
    }

    boost::shared_ptr<flat::Figure> figure(std::size_t which = 0) const {
        return scene::item::as<flat::Figure>(made.items[made.figures[which].item]);
    }

    boost::shared_ptr<flat::Joint> joint(const std::string& name) const {
        const boost::shared_ptr<flat::Joint> found = scene::item::as<flat::Joint>(held->named(name));
        BOOST_REQUIRE_MESSAGE(found, name << " is no 2D joint");
        return found;
    }

    const flat::Attachment& attachment(const std::string& name) const {
        const flat::Setup& setup = figure()->setup();
        const auto found = std::ranges::find(setup.attachments, name, &flat::Attachment::name);
        BOOST_REQUIRE_MESSAGE(found != setup.attachments.end(), "there is no " << name);
        return *found;
    }

    scene::figure::Translation translated(std::size_t which = 0) const {
        const auto found = scene::figure::Translation::of(scene::figure::Source::of(*held, *figure(which)));
        BOOST_REQUIRE_MESSAGE(found.has_value(), (found ? std::string() : found.error().reason));
        return *found;
    }

    bool noted(const std::string& text) const {
        return std::ranges::any_of(made.notes, [&text](const std::string& note) { return note.contains(text); });
    }

    boost::shared_ptr<scene::Scene> held = boost::make_shared<scene::Scene>();
    scene::exchange::Import made;
};

/** An image no file stands for, by a whole path as an import has it. **/
std::string patch() {
    return boost::filesystem::absolute("pictures/patch.png").generic_string();
}

std::string pathOf(const std::string& name) {
    return (boost::filesystem::path(V3D_RIG_DATA) / name).string();
}

interchange::Scene readFile(const std::string& name) {
    const interchange::Read read = interchange::gltf::read(pathOf(name), {});
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return read->scene;
}

/** Whether a triangle's corners are another's, from the first of either. **/
bool sameTriangle(std::size_t at, const rig::Part& one, const rig::Part& other, float scale) {
    for (std::size_t turn = 0; turn < 3; turn++) {
        bool same = true;
        for (std::size_t corner = 0; corner < 3; corner++) {
            const std::size_t from = one.indices[at + corner];
            const std::size_t to = other.indices[at + ((corner + turn) % 3)];
            same = same && glm::distance(one.positions[from], other.positions[to] * scale) < 2e-4F * scale && glm::distance(one.uvs[from], other.uvs[to]) < 1e-4F;
        }
        if (same) {
            return true;
        }
    }
    return false;
}

/** Check that some parts are what the engine gives for the file's rig. **/
void checkParts(const std::vector<rig::Part>& made, const std::vector<rig::Part>& wanted, float scale = 1.0F) {
    BOOST_REQUIRE_EQUAL(made.size(), wanted.size());
    for (std::size_t each = 0; each < wanted.size(); each++) {
        BOOST_TEST_CONTEXT("part " << each) {
            const rig::Part& part = made[each];
            const rig::Part& same = wanted[each];
            BOOST_CHECK(part.kind == same.kind);
            BOOST_CHECK_EQUAL(part.slot, same.slot);
            BOOST_CHECK(part.colour == same.colour && part.dark == same.dark && part.blend == same.blend && part.outside == same.outside);
            BOOST_REQUIRE_EQUAL(part.indices.size(), same.indices.size());
            for (std::size_t at = 0; at < same.indices.size(); at += 3) {
                BOOST_CHECK(sameTriangle(at, part, same, scale));
            }
            if (same.kind == rig::Part::Kind::ClipStart) {
                BOOST_REQUIRE_EQUAL(part.positions.size(), same.positions.size());
                for (std::size_t point = 0; point < same.positions.size(); point++) {
                    BOOST_CHECK_SMALL(glm::distance(part.positions[point], same.positions[point] * scale), 2e-4F * scale);
                }
            }
        }
    }
}

/** Check a figure at some frames of the file's clip, whose joints alone are keyed here. **/
void checkFrames(const Bench& bench, const rig::Rig& source, const rig::Clip& clip, float scale = 1.0F) {
    rig::Clip joints;
    joints.duration = clip.duration;
    joints.joints = clip.joints;
    const scene::figure::Translation translation = bench.translated();
    for (const float part : { 0.0F, 0.13F, 0.5F, 0.77F, 1.0F }) {
        const float time = clip.duration * part;
        BOOST_TEST_CONTEXT("at " << time) {
            rig::Pose pose = rig::rest(source);
            rig::sample(source, joints, time, &pose);
            for (std::size_t skin = 0; skin < source.skins.size(); skin++) {
                std::vector<rig::Part> wanted;
                rig::parts(source, pose, skin, &wanted);
                std::vector<rig::Part> made;
                rig::parts(translation.rig, translation.pose(*bench.held, bench.held->evaluate(time * RATE)), skin, &made);
                checkParts(made, wanted, scale);
            }
        }
    }
}

/** A rig of one joint in a scene, beneath a node called "stage". **/
interchange::Scene small() {
    interchange::Scene file;
    file.nodes = { { .name = "stage" }, { .name = "root", .parent = 0 } };
    interchange::figure::Figure figure;
    figure.rig.name = "doll";
    figure.rig.joints = { { .name = "root" } };
    figure.rig.slots = { { .name = "skin", .joint = 0, .names = { "patch" }, .attachment = 0 } };
    figure.rig.images = { { .texture = patch() } };
    figure.rig.attachments = { rig::attachment::Mesh{ .vertices = { .positions = { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 1.0F, 1.0F }, { 0.0F, 1.0F } } },
        .uvs = { { 0.0F, 1.0F }, { 1.0F, 1.0F }, { 1.0F, 0.0F }, { 0.0F, 0.0F } }, .triangles = { 0, 1, 2, 0, 2, 3 }, .images = { .images = { 0 } } } };
    figure.rig.skins = { { .name = "default", .attachments = { { { 0, 0 }, 0 } }, .joints = {} } };
    figure.joints = { 1 };
    file.figures = { figure };
    return file;
}

BOOST_AUTO_TEST_SUITE(import_figures_test)

/**
 * Each fixture gives the parts the engine gives the rig the asset library reads from it, in every
 * skin, at rest and through its clip.
 **/
BOOST_AUTO_TEST_CASE(a_figure_shows_the_parts_of_the_files_rig) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager assets(V3D_RIG_DATA, logger);
    v3d::asset::media::registerLoaders(assets, logger);
    for (const std::string name : { "figure.glb", "effects.glb" }) {
        BOOST_TEST_CONTEXT(name) {
            const boost::shared_ptr<v3d::asset::media::kind::Rig> loaded = assets.load<v3d::asset::media::kind::Rig>(name).value_or(nullptr);
            BOOST_REQUIRE(loaded);
            const v3d::asset::media::kind::Rig::Figure& source = loaded->figures().front();
            const Bench bench(readFile(name));
            BOOST_REQUIRE_EQUAL(bench.made.figures.size(), 1U);
            BOOST_CHECK_EQUAL(bench.figure()->name(), source.rig->name);
            BOOST_CHECK_EQUAL(bench.figure()->lit(), source.rig->lit);
            const scene::figure::Translation made = bench.translated();
            BOOST_REQUIRE_EQUAL(made.rig.attachments.size(), source.rig->attachments.size());
            for (std::size_t each = 0; each < made.rig.attachments.size(); each++) {
                BOOST_CHECK_EQUAL(made.rig.attachments[each].index(), source.rig->attachments[each].index());
            }
            checkFrames(bench, *source.rig, source.clips.front());
        }
    }
}

/**
 * The joints hang as the rig has them, rest at its setup, and are keyed from there in degrees.
 **/
BOOST_AUTO_TEST_CASE(a_joint_rests_at_the_setup) {
    const interchange::Scene file = readFile("effects.glb");
    const Bench bench(file);
    const rig::Rig& source = file.figures.front().rig;
    const scene::figure::Translation made = bench.translated();
    BOOST_REQUIRE_EQUAL(made.rig.joints.size(), source.joints.size());
    for (std::size_t each = 0; each < source.joints.size(); each++) {
        const rig::Joint& joint = made.rig.joints[each];
        const rig::Joint& same = source.joints[each];
        BOOST_TEST_CONTEXT(same.name) {
            BOOST_CHECK_EQUAL(joint.name, same.name);
            BOOST_CHECK_EQUAL(joint.parent, same.parent);
            BOOST_CHECK(joint.inherit == same.inherit);
            BOOST_CHECK_CLOSE(joint.length, same.length, 1e-3F);
            BOOST_CHECK_SMALL(glm::distance(joint.shear, same.shear), 1e-6F);
        }
    }
}

/**
 * A key past half a turn, and a length, come over whole. Lengths are in the document's unit, and
 * angles and scales are not lengths.
 **/
BOOST_AUTO_TEST_CASE(a_figure_takes_the_documents_unit) {
    interchange::Scene file = small();
    interchange::figure::Figure& figure = file.figures.front();
    figure.rig.joints = { { .name = "root", .translation = glm::vec2(1.0F, 2.0F), .rotation = glm::radians(30.0F), .scale = glm::vec2(2.0F, 1.0F), .length = 0.5F } };
    figure.rig.lit = true;
    using Path = rig::Clip::JointChannel::Path;
    figure.clips = { { .name = "turn", .duration = 1.0F, .joints = {
        { .joint = 0, .path = Path::Rotation, .keys = { .times = { 0.0F, 1.0F }, .values = { { glm::radians(30.0F), 0.0F }, { glm::radians(750.0F), 0.0F } } } },
        { .joint = 0, .path = Path::Translation, .keys = { .interpolation = v3d::animation::Channel::Interpolation::CubicSpline, .times = { 0.0F, 1.0F },
            .values = { { 0.0F, 0.0F }, { 1.0F, 2.0F }, { 3.0F, 0.0F }, { 0.0F, 1.0F }, { 4.0F, 2.0F }, { 0.0F, 0.0F } } } },
        { .joint = 0, .path = Path::Scale, .keys = { .times = { 0.0F, 1.0F }, .values = { { 2.0F, 1.0F }, { 4.0F, 3.0F } } } } } } };
    const Bench bench(file, "", 0.01);
    BOOST_CHECK(bench.figure()->lit());
    BOOST_CHECK(bench.translated().rig.lit);
    const boost::shared_ptr<flat::Joint> root = bench.joint("root");
    BOOST_CHECK_CLOSE(root->length(), 50.0F, 1e-3F);
    BOOST_CHECK_CLOSE(root->pose().rest.translation.y, 200.0F, 1e-3F);
    const flat::Pose end = *bench.held->evaluate(RATE).pose(*root).flat;
    BOOST_CHECK_CLOSE(end.own.rotation, 720.0F, 1e-3F);
    BOOST_CHECK_CLOSE(end.own.scale.x, 2.0F, 1e-3F);
    BOOST_CHECK_CLOSE(end.own.translation.x, 300.0F, 1e-3F);
    checkFrames(bench, figure.rig, figure.clips.front(), 100.0F);
}

/**
 * The first clip is read, or the one that is named, and the others are noted. What the editor
 * cannot key or hold is noted too.
 **/
BOOST_AUTO_TEST_CASE(one_clip_is_read) {
    interchange::Scene file = small();
    interchange::figure::Figure& figure = file.figures.front();
    const auto turning = [](const std::string& name, float angle) {
        return rig::Clip{ .name = name, .duration = 1.0F, .joints = { { .joint = 0, .path = rig::Clip::JointChannel::Path::Rotation,
            .keys = { .times = { 0.0F, 1.0F }, .values = { { 0.0F, 0.0F }, { angle, 0.0F } } } } } };
    };
    figure.clips = { turning("one", 1.0F), turning("two", 2.0F) };
    figure.clips[1].attachments = { { .slot = 0, .keys = { .times = { 0.0F }, .values = { -1 } } } };
    figure.rig.events = { { .name = "step" } };
    const auto angle = [](const Bench& bench) { return bench.held->evaluate(RATE).pose(*bench.joint("root")).flat->own.rotation; };
    const Bench first(file);
    BOOST_CHECK_CLOSE(angle(first), glm::degrees(1.0F), 1e-3F);
    BOOST_CHECK(first.noted("the figure doll has clips that are left out, since one is read: two"));
    BOOST_CHECK(first.noted("the figure doll has events, which are left out"));
    const Bench second(file, "two");
    BOOST_CHECK_CLOSE(angle(second), glm::degrees(2.0F), 1e-3F);
    BOOST_CHECK(second.noted("since one is read: one"));
    BOOST_CHECK(second.noted("the figure doll has keys of what slots show, which are left out"));
}

/**
 * Joints of one name are numbered with a note. A joint keeps its name in the rig when another item
 * of the scene has it. A node between two joints stays beneath the first of them.
 **/
BOOST_AUTO_TEST_CASE(names_and_nodes_between_are_kept) {
    interchange::Scene file = small();
    interchange::figure::Figure& figure = file.figures.front();
    file.nodes = { { .name = "stage" }, { .name = "root", .parent = 0 }, { .name = "between", .parent = 1 }, { .name = "arm", .parent = 2 }, { .name = "arm", .parent = 1 } };
    figure.rig.joints = { { .name = "root" }, { .name = "arm", .parent = 0 }, { .name = "arm", .parent = 0 } };
    figure.joints = { 1, 3, 4 };
    Bench bench(file);
    BOOST_CHECK(bench.noted("the figure doll has more than one joint called arm, so one is called arm.001"));
    const boost::shared_ptr<flat::Joint> root = bench.joint("root");
    BOOST_CHECK(bench.held->parent(root->id()) == bench.figure());
    BOOST_CHECK(bench.held->parent(bench.joint("arm")->id()) == root);
    BOOST_CHECK(bench.held->parent(bench.joint("arm.001")->id()) == root);
    BOOST_CHECK(bench.held->parent(bench.held->named("between")->id()) == root);

    // the same figure again, whose items take other names
    const scene::exchange::Import first = bench.made;
    bench.made = scene::exchange::importScene(file, { .rate = RATE, .measure = [](const std::string& /*texture*/) { return SIZE; } });
    bench.again();
    BOOST_CHECK_EQUAL(bench.figure()->name(), "doll.001");
    BOOST_CHECK_EQUAL(bench.joint("root.001")->rigName(), "root");
    BOOST_REQUIRE_EQUAL(bench.held->images().size(), 1U);
    BOOST_CHECK_EQUAL(bench.held->images().front()->parts.size(), 1U);
    BOOST_CHECK(bench.attachment("patch").images() == scene::item::as<flat::Figure>(first.items[first.figures[0].item])->setup().attachments[0].images());
}

/**
 * Joints at the top of a file, or beneath a joint of another figure, get a figure item of their
 * own.
 **/
BOOST_AUTO_TEST_CASE(a_figure_no_node_stands_for_gets_an_item) {
    interchange::Scene file = small();
    file.nodes = { { .name = "root" }, { .name = "hat", .parent = 0 } };
    file.figures.front().joints = { 0 };
    file.figures.push_back(file.figures.front());
    file.figures.back().rig.name = "hat";
    file.figures.back().rig.joints.front().name = "brim";
    file.figures.back().joints = { 1 };
    const Bench bench(file);
    BOOST_REQUIRE_EQUAL(bench.made.figures.size(), 2U);
    BOOST_CHECK(!bench.held->parent(bench.figure()->id()));
    BOOST_CHECK(bench.held->parent(bench.joint("root")->id()) == bench.figure(0));
    BOOST_CHECK(bench.held->parent(bench.figure(1)->id()) == bench.joint("root"));
    BOOST_CHECK(bench.held->parent(bench.joint("brim")->id()) == bench.figure(1));
    BOOST_CHECK_EQUAL(bench.translated(1).rig.joints.size(), 1U);
}

/**
 * A joint scaled to nothing rests at a scale of 1 and is posed to nothing.
 **/
BOOST_AUTO_TEST_CASE(a_joint_scaled_to_nothing_is_posed_there) {
    interchange::Scene file = small();
    file.figures.front().rig.joints.front().scale = glm::vec2(0.0F, 3.0F);
    const Bench bench(file);
    const flat::Pose pose = bench.joint("root")->pose();
    BOOST_CHECK(pose.rest.scale == glm::vec2(1.0F, 3.0F));
    BOOST_CHECK(pose.own.scale == glm::vec2(0.0F, 1.0F));
    BOOST_CHECK(bench.noted("the joint root with a placement that is no rest"));
}

/**
 * A mesh keeps its targets, by their names, and gives them back. A point that follows no
 * joint has its offsets in the space of the slot's.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_keeps_its_targets) {
    interchange::Scene file = small();
    rig::Rig& source = file.figures.front().rig;
    source.joints.front().rotation = glm::radians(90.0F);
    rig::attachment::Mesh& mesh = std::get<rig::attachment::Mesh>(source.attachments.front());
    mesh.targets = { { { 1.0F, 0.0F }, { 0.0F, 0.0F }, { 0.0F, 0.0F }, { 0.0F, 2.0F } }, { { 0.0F, 0.0F }, { 0.0F, 0.0F }, { 3.0F, 0.0F }, { 0.0F, 0.0F } } };
    mesh.targetNames = { "smile", "" };
    for (const bool weighted : { false, true }) {
        if (weighted) {
            mesh.vertices.influences = { { { .joint = 0, .weight = 1.0F } }, {}, { { .joint = 0, .weight = 1.0F } }, {} };
        }
        BOOST_TEST_CONTEXT("weighted " << weighted) {
            const Bench bench(file);
            const scene::figure::Translation translation = bench.translated();
            const rig::attachment::Mesh& made = std::get<rig::attachment::Mesh>(translation.rig.attachments.front());
            BOOST_CHECK((made.targetNames == std::vector<std::string>{ "smile", "target" }));
            BOOST_REQUIRE_EQUAL(made.targets.size(), 2U);
            // a point and its offset move alike, so the shapes the targets make are the same
            rig::Rig bent = source;
            rig::Rig back = translation.rig;
            for (rig::Rig* const each : { &bent, &back }) {
                rig::attachment::Mesh& shape = std::get<rig::attachment::Mesh>(each->attachments.front());
                for (std::size_t point = 0; point < shape.vertices.positions.size(); point++) {
                    shape.vertices.positions[point] += shape.targets[0][point] + (0.5F * shape.targets[1][point]);
                }
            }
            std::vector<rig::Part> wanted;
            rig::parts(bent, rig::rest(bent), 0, &wanted);
            std::vector<rig::Part> parts;
            rig::parts(back, rig::rest(back), 0, &parts);
            checkParts(parts, wanted);
        }
    }
}

/**
 * A mesh whose image is not whole pixels shows the same of it on whole ones, and so does a mesh
 * linked to it.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_shows_the_same_on_whole_pixels) {
    interchange::Scene file = small();
    rig::Rig& source = file.figures.front().rig;
    source.images = { { .texture = patch(), .min = glm::vec2(0.11F, 0.27F), .max = glm::vec2(0.43F, 0.81F) },
        { .texture = patch(), .min = glm::vec2(0.0F), .max = glm::vec2(0.5F) } };
    source.slots.push_back({ .name = "copy", .joint = 0, .names = { "copy" }, .attachment = 0 });
    source.attachments.push_back(rig::attachment::LinkedMesh{ .source = 0, .images = { .images = { 0 } } });
    source.skins.front().attachments[{ 1, 0 }] = 1;
    const Bench bench(file);
    std::vector<rig::Part> wanted;
    rig::parts(source, rig::rest(source), 0, &wanted);
    const scene::figure::Translation translation = bench.translated();
    std::vector<rig::Part> made;
    rig::parts(translation.rig, rig::rest(translation.rig), 0, &made);
    checkParts(made, wanted);
    BOOST_REQUIRE_EQUAL(bench.made.pictures.size(), 1U);
    BOOST_REQUIRE_EQUAL(bench.made.pictures.front().file.parts.size(), 1U);
    const scene::image::Area area = bench.made.pictures.front().file.parts.front().area.value_or(scene::image::Area());
    BOOST_CHECK(area.corner == glm::uvec2(7U, 17U) && area.size == glm::uvec2(21U, 35U));
}

/**
 * A mesh with three triangles on an edge, one of them the other way up, shows every one.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_no_geometry_holds_is_parted) {
    interchange::Scene file = small();
    rig::attachment::Mesh& mesh = std::get<rig::attachment::Mesh>(file.figures.front().rig.attachments.front());
    // the last names a point twice, and point 3 is in none
    mesh.triangles = { 0, 1, 2, 0, 1, 2, 1, 0, 2, 0, 0, 1 };
    const Bench bench(file);
    const flat::Mesh& made = std::get<flat::Mesh>(bench.attachment("patch").shape);
    BOOST_CHECK_EQUAL(made.geometry->faceCount(), 3U);
    BOOST_CHECK(bench.noted("has more than two triangles on an edge"));
    const scene::figure::Translation translation = bench.translated();
    std::vector<rig::Part> parts;
    rig::parts(translation.rig, rig::rest(translation.rig), 0, &parts);
    BOOST_REQUIRE_EQUAL(parts.size(), 1U);
    BOOST_CHECK_EQUAL(parts.front().indices.size(), 9U);
}

/**
 * What cannot be made is left out with a note, and the rest stays. A slot that showed it shows
 * nothing, and a mesh linked to it goes too.
 **/
BOOST_AUTO_TEST_CASE(what_cannot_be_held_is_left_out) {
    interchange::Scene file = small();
    rig::Rig& source = file.figures.front().rig;
    source.images.push_back({ .texture = "" });
    std::get<rig::attachment::Mesh>(source.attachments.front()).images = { .images = { 1 } };
    source.slots.push_back({ .name = "skin", .joint = 0, .names = { "copy", "box" }, .attachment = 1 });
    source.attachments.push_back(rig::attachment::LinkedMesh{ .source = 0, .images = { .images = { 0 } } });
    source.attachments.push_back(rig::attachment::Region{ .size = glm::vec2(-2.0F, 1.0F), .images = { .images = { 0 } } });
    source.skins.front().attachments[{ 1, 0 }] = 1;
    source.skins.front().attachments[{ 1, 1 }] = 2;
    const Bench bench(file);
    BOOST_CHECK(bench.noted("the figure doll: patch on the slot skin is left out, because it shows an image that is in no file"));
    BOOST_CHECK(bench.noted("the figure doll: copy on the slot skin.001 is left out, because it is linked to a mesh that is left out"));
    const flat::Setup& setup = bench.figure()->setup();
    BOOST_REQUIRE_EQUAL(setup.attachments.size(), 1U);
    BOOST_CHECK(setup.slots[0].shows.empty());
    BOOST_CHECK_EQUAL(setup.slots[1].shows, "box");
    // a region half the size below zero is a mirrored one
    BOOST_CHECK(std::get<flat::Region>(setup.attachments[0].shape).scale == glm::vec2(-1.0F, 1.0F));
}

/**
 * An undo leaves nothing of an import, and a redo puts the same back. The images another figure
 * shows stay.
 **/
BOOST_AUTO_TEST_CASE(an_import_is_undone_whole) {
    Bench bench(readFile("effects.glb"));
    const std::string once = look(*bench.held);
    bench.made = scene::exchange::importScene(readFile("effects.glb"), { .rate = RATE, .measure = [](const std::string& /*texture*/) { return SIZE; } });
    const boost::shared_ptr<v3d::editor::command::Import> command = bench.again();
    const std::string twice = look(*bench.held);
    BOOST_CHECK_NE(once, twice);
    command->undo();
    BOOST_CHECK_EQUAL(look(*bench.held), once);
    command->redo();
    BOOST_CHECK_EQUAL(look(*bench.held), twice);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
