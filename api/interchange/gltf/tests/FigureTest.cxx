/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Event.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Image.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/Slot.h>
#include <api/asset/media/kind/Rig.h>
#include <api/asset/media/tests/ChangedGlb.h>
#include <api/asset/media/tests/LoadedGlb.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Image.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/tests/Shapes.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

namespace json = boost::json;
namespace rig = v3d::animation::rig;
using fixtures::Change;
using fixtures::extensionOf;
using v3d::interchange::Imported;
using v3d::interchange::Node;
using v3d::interchange::Scene;
using v3d::interchange::figure::Figure;
using Loaded = v3d::asset::media::kind::Rig;

// api/asset/tests/generators/make_rig_fixtures.py makes both in Blender. The figure's root joint is
// node 14 and its head joint node 6. Node 16 holds the figure, and node 12 is an attachment
const char* const FIGURE = "rigs/figure.glb";
const char* const EFFECTS = "rigs/effects.glb";

constexpr std::size_t HEAD = 6;
constexpr std::size_t BODY_PART = 12;
constexpr std::size_t HOLDER = 16;

/** A fixture with its JSON changed, read as a scene. **/
v3d::interchange::Read readChanged(const char* name, const Change& change) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_figure_%%%%%%%%");
    fixtures::writeChanged(name, directory, change);
    const v3d::interchange::Read read = v3d::interchange::gltf::read((directory / fixtures::CHANGED).string(), V3D_MATERIALX_LIBRARIES);
    boost::filesystem::remove_all(directory);
    return read;
}

Imported imported(const char* name, const Change& change) {
    const v3d::interchange::Read read = readChanged(name, change);
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return *read;
}

void unchanged(json::object& /*document*/) {
}

json::array& nodesOf(json::object& document) {
    return document["nodes"].as_array();
}

/** Give the file's scene another root, which wears a mesh of the figure's. **/
std::size_t addRoot(json::object& document, const char* name) {
    json::array& nodes = nodesOf(document);
    const std::size_t added = nodes.size();
    nodes.push_back(json::object{ { "name", name }, { "mesh", nodes[BODY_PART].at("mesh") } });
    document["scenes"].as_array()[0].as_object()["nodes"].as_array().push_back(added);
    return added;
}

/** Key a node's translation with the keys the clip gives another's. **/
void keyTranslation(json::object& document, std::size_t node) {
    json::array& channels = fixtures::animationOf(document, 0)["channels"].as_array();
    const auto* const found = std::ranges::find_if(channels, [](const json::value& channel) { return channel.at("target").at("path").as_string() == "translation"; });
    BOOST_REQUIRE(found != channels.end());
    const json::value sampler = found->at("sampler");
    channels.push_back(json::object{ { "sampler", sampler }, { "target", { { "node", node }, { "path", "translation" } } } });
}

const Node& nodeNamed(const Scene& scene, const std::string& name) {
    return scene.nodes[v3d::interchange::test::nodeCalled(scene, name)];
}

bool noted(const Imported& read, const std::string& says) {
    return std::ranges::any_of(read.notes, [&says](const std::string& note) { return note.find(says) != std::string::npos; });
}

template <typename T, typename Name>
std::vector<std::string> namesOf(const std::vector<T>& all, Name name) {
    std::vector<std::string> names;
    names.reserve(all.size());
    for (const T& each : all) {
        names.push_back(each.*name);
    }
    return names;
}

void sameParts(const std::vector<rig::Part>& found, const std::vector<rig::Part>& expected) {
    BOOST_REQUIRE_EQUAL(found.size(), expected.size());
    for (std::size_t part = 0; part < found.size(); part++) {
        BOOST_TEST((found[part].kind == expected[part].kind));
        BOOST_TEST(found[part].slot == expected[part].slot);
        BOOST_TEST(found[part].attachment == expected[part].attachment);
        BOOST_TEST(found[part].image == expected[part].image);
        BOOST_TEST((found[part].positions == expected[part].positions));
        BOOST_TEST((found[part].uvs == expected[part].uvs));
        BOOST_TEST(found[part].indices == expected[part].indices, boost::test_tools::per_element());
        BOOST_TEST((found[part].colour == expected[part].colour));
    }
}

/** Check that a scene's figure is the rig a game loads, and plays as it. **/
void sameFigure(const Figure& found, const Loaded::Figure& expected) {
    const rig::Rig& held = found.rig;
    const rig::Rig& game = *expected.rig;
    BOOST_TEST(held.name == game.name);
    BOOST_TEST(held.lit == game.lit);
    BOOST_TEST(namesOf(held.joints, &rig::Joint::name) == namesOf(game.joints, &rig::Joint::name), boost::test_tools::per_element());
    BOOST_TEST(namesOf(held.slots, &rig::Slot::name) == namesOf(game.slots, &rig::Slot::name), boost::test_tools::per_element());
    BOOST_TEST(namesOf(held.skins, &rig::Skin::name) == namesOf(game.skins, &rig::Skin::name), boost::test_tools::per_element());
    BOOST_TEST(namesOf(held.events, &v3d::animation::Event::name) == namesOf(game.events, &v3d::animation::Event::name), boost::test_tools::per_element());
    BOOST_TEST(held.attachments.size() == game.attachments.size());
    BOOST_TEST(held.constraints.size() == game.constraints.size());
    BOOST_REQUIRE_EQUAL(held.images.size(), game.images.size());
    for (std::size_t image = 0; image < held.images.size(); image++) {
        BOOST_TEST((held.images[image].min == game.images[image].min && held.images[image].max == game.images[image].max));
    }
    BOOST_TEST(namesOf(found.clips, &rig::Clip::name) == namesOf(expected.clips, &rig::Clip::name), boost::test_tools::per_element());

    for (std::size_t clip = 0; clip < found.clips.size(); clip++) {
        BOOST_TEST(found.clips[clip].duration == expected.clips[clip].duration);
        for (std::size_t skin = 0; skin < held.skins.size(); skin++) {
            for (const float time : { 0.0F, 0.3F, 0.7F, 1.0F }) {
                rig::Pose pose = rig::rest(held);
                rig::Pose played = rig::rest(game);
                rig::sample(held, found.clips[clip], time, &pose);
                rig::sample(game, expected.clips[clip], time, &played);
                std::vector<rig::Part> parts;
                std::vector<rig::Part> drawn;
                rig::parts(held, pose, skin, &parts);
                rig::parts(game, played, skin, &drawn);
                BOOST_TEST(!parts.empty());
                sameParts(parts, drawn);
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE(figure_test)

/** A scene's figures are the rigs a game loads from the same file, and play as they do. **/
BOOST_AUTO_TEST_CASE(a_figure_is_the_rig_a_game_loads) {
    for (const char* const name : { FIGURE, EFFECTS }) {
        const Imported read = imported(name, unchanged);
        const auto game = fixtures::loadFrom<Loaded>("data", name);
        BOOST_REQUIRE(game.has_value());
        BOOST_REQUIRE_EQUAL(read.scene.figures.size(), (*game)->figures().size());
        for (std::size_t figure = 0; figure < read.scene.figures.size(); figure++) {
            sameFigure(read.scene.figures[figure], (*game)->figures()[figure]);
        }
        BOOST_TEST(noted(read, "is a cut-out rig, and only its joints are nodes"));
    }
}

/**
 * A joint is a node of the scene. An attachment is neither a node nor a mesh, a material only
 * attachments wear is none of the scene's, and the clip's keys are the figure's alone.
 **/
BOOST_AUTO_TEST_CASE(only_the_joints_of_a_figure_are_nodes) {
    const Scene scene = imported(FIGURE, unchanged).scene;
    BOOST_REQUIRE_EQUAL(scene.figures.size(), 1U);
    const Figure& figure = scene.figures[0];
    BOOST_REQUIRE_EQUAL(figure.joints.size(), figure.rig.joints.size());
    for (std::size_t joint = 0; joint < figure.joints.size(); joint++) {
        BOOST_TEST(scene.nodes[figure.joints[joint]].name == figure.rig.joints[joint].name);
    }
    // the node that holds the figure, and the joints
    BOOST_TEST(scene.nodes.size() == figure.joints.size() + 1);
    BOOST_TEST(scene.meshes.empty());
    BOOST_TEST(scene.skins.empty());
    BOOST_TEST(scene.materials.empty());
    BOOST_TEST(scene.channels.empty());
    BOOST_TEST(scene.weightKeys.empty());
    BOOST_TEST(!figure.clips[0].joints.empty());
}

/** A texture within the file is one of the scene's images, and one in a file is its whole path. **/
BOOST_AUTO_TEST_CASE(a_figures_textures_are_named_as_a_materials_are) {
    const Scene scene = imported(FIGURE, unchanged).scene;
    BOOST_REQUIRE_EQUAL(scene.images.size(), 1U);
    BOOST_TEST(!scene.images[0].bytes.empty());
    for (const rig::Image& image : scene.figures[0].rig.images) {
        BOOST_TEST(image.texture == scene.images[0].name);
    }

    const Scene linked = imported(FIGURE, [](json::object& document) {
        document["images"].as_array()[0] = json::object{ { "uri", "pictures/atlas.png" } };
    }).scene;
    BOOST_TEST(linked.images.empty());
    const boost::filesystem::path texture(linked.figures[0].rig.images[0].texture);
    BOOST_TEST(texture.is_absolute());
    BOOST_TEST(texture.filename().string() == "atlas.png");
}

/** What stands beside a figure is read as it is without one, though they share a mesh. **/
BOOST_AUTO_TEST_CASE(a_mesh_beside_a_figure_is_read) {
    const Scene scene = imported(FIGURE, [](json::object& document) { keyTranslation(document, addRoot(document, "crate")); }).scene;
    BOOST_REQUIRE_EQUAL(scene.figures.size(), 1U);
    BOOST_REQUIRE_EQUAL(scene.meshes.size(), 1U);
    const Node& crate = nodeNamed(scene, "crate");
    BOOST_TEST(crate.mesh.has_value());
    BOOST_REQUIRE_EQUAL(scene.materials.size(), 1U);
    BOOST_TEST(scene.images.size() == 1U);
    BOOST_REQUIRE_EQUAL(scene.channels.size(), 1U);
    BOOST_TEST(scene.nodes[scene.channels[0].node].name == "crate");
}

/** An attachment with something of the scene's beneath it places that, and shows no mesh. **/
BOOST_AUTO_TEST_CASE(an_attachment_that_holds_a_node_is_one) {
    const Scene scene = imported(FIGURE, [](json::object& document) {
        json::array& nodes = nodesOf(document);
        nodes[BODY_PART].as_object()["children"] = json::array{ nodes.size() };
        nodes.push_back(json::object{ { "name", "badge" } });
    }).scene;
    const Node& holder = nodeNamed(scene, "body.plain");
    BOOST_TEST(!holder.mesh.has_value());
    BOOST_REQUIRE(nodeNamed(scene, "badge").parent.has_value());
    BOOST_TEST(&scene.nodes[*nodeNamed(scene, "badge").parent] == &holder);
    BOOST_TEST(scene.nodes.size() == scene.figures[0].joints.size() + 3);
}

/** A figure whose joints are outside the scene that is read is left out, and the rest is read. **/
BOOST_AUTO_TEST_CASE(a_figure_outside_the_scene_is_left_out) {
    const Imported read = imported(FIGURE, [](json::object& document) {
        addRoot(document, "crate");
        json::array& roots = document["scenes"].as_array()[0].as_object()["nodes"].as_array();
        roots.erase(std::ranges::find(roots, json::value(HOLDER)));
    });
    BOOST_TEST(read.scene.figures.empty());
    BOOST_TEST(read.scene.nodes.size() == 1U);
    BOOST_TEST(read.scene.meshes.size() == 1U);
    BOOST_TEST(noted(read, "has a joint outside the scene that is read, so it is left out"));
}

/** A broken rig refuses the file, in the words a game's loader has for it. **/
BOOST_AUTO_TEST_CASE(a_broken_figure_refuses_the_file) {
    const auto refused = [](const char* name, const std::string& says, const Change& change) {
        const v3d::interchange::Read read = readChanged(name, change);
        const auto game = fixtures::loadChanged<Loaded>(name, change);
        BOOST_REQUIRE_MESSAGE(!read.has_value(), "the file was read, and should have been refused for: " << says);
        BOOST_REQUIRE(!game.has_value());
        // the two are read from paths of their own
        const auto reason = [&says](const std::string& given) {
            const std::size_t at = given.find("holds a rig that cannot be read: ");
            BOOST_REQUIRE_MESSAGE(at != std::string::npos, given);
            BOOST_TEST(given.find(says, at) != std::string::npos, "the refusal \"" << given << "\" does not say \"" << says << "\"");
            return given.substr(at);
        };
        BOOST_TEST(reason(read.error().reason) == reason(game.error().reason));
    };
    const auto rigOf = [](json::object& document) -> json::object& { return extensionOf(document)["rigs"].as_array()[0].as_object(); };
    refused(FIGURE, "comes before its parent", [&rigOf](json::object& document) {
        json::array& joints = rigOf(document)["joints"].as_array();
        std::swap(joints[0], joints[1]);
    });
    refused(FIGURE, "is not one of its joints", [&rigOf](json::object& document) { rigOf(document)["slots"].as_array()[0].as_object()["joint"] = HOLDER; });
    refused(FIGURE, "has no V3D_rig of its own", [&rigOf](json::object& document) {
        rigOf(document)["skins"].as_array()[1].as_object()["attachments"].as_array().push_back(HOLDER);
    });
    refused(FIGURE, "which no skin gives it", [&rigOf](json::object& document) { rigOf(document)["slots"].as_array()[5].as_object()["attachment"] = "fist"; });
    refused(FIGURE, "is on a slot the rig does not hold", [](json::object& document) { extensionOf(nodesOf(document)[0].as_object())["slot"] = 9; });
    refused(FIGURE, "key a slot the file does not hold", [](json::object& document) {
        for (json::value& channel : fixtures::animationOf(document, 0)["channels"].as_array()) {
            json::object& target = channel.as_object()["target"].as_object();
            if (target.contains("extensions")) {
                target["extensions"].as_object()["KHR_animation_pointer"].as_object()["pointer"] = "/extensions/V3D_rig/rigs/0/slots/9/order";
                return;
            }
        }
    });
    refused(EFFECTS, "is not one of its meshes", [](json::object& document) { extensionOf(nodesOf(document)[8].as_object())["source"] = 0; });
    refused(EFFECTS, "which is not one of the rig's joints", [](json::object& document) {
        document["skins"].as_array()[0].as_object()["joints"].as_array()[2] = 10;
    });
    refused(EFFECTS, "shows a frame at rest that it does not hold", [](json::object& document) {
        extensionOf(nodesOf(document)[2].as_object())["sequence"].as_object()["frame"] = 3;
    });
    refused(EFFECTS, "five ways a joint inherits", [](json::object& document) { extensionOf(nodesOf(document)[3].as_object())["inherit"] = 9; });
    refused(EFFECTS, "ends at a slot the rig does not hold", [](json::object& document) { extensionOf(nodesOf(document)[11].as_object())["end"] = 40; });
    refused(EFFECTS, "bind points that no joint weights", [](json::object& document) {
        for (json::value& node : nodesOf(document)) {
            json::object& fields = extensionOf(node.as_object());
            if (fields.contains("type") && fields["type"] == "path") {
                fields["inverseBindMatrices"] = 5;
            }
        }
    });
    refused(EFFECTS, "", [&rigOf](json::object& document) { rigOf(document)["constraints"] = { { { "type", "rope" }, { "name", "reach" } } }; });
    refused(FIGURE, "", [&rigOf](json::object& document) { rigOf(document)["events"].as_array()[0].as_object()["volume"] = "loud"; });
}

/** V3D_rig on a model gives it events and constraints, and the model is read as any is. **/
BOOST_AUTO_TEST_CASE(a_model_with_no_rig_has_no_figure) {
    const Imported read = imported(FIGURE, [](json::object& document) {
        extensionOf(document).erase("rigs");
        document.erase("animations");
    });
    BOOST_TEST(read.scene.figures.empty());
    BOOST_TEST(read.scene.meshes.size() == 9U);
    BOOST_TEST(nodeNamed(read.scene, "head").parent.has_value());
}

/** Until a writer writes one, it says that it leaves a figure out. **/
BOOST_AUTO_TEST_CASE(a_figure_that_is_not_written_is_noted) {
    const Scene scene = imported(FIGURE, unchanged).scene;
    boost::filesystem::create_directories("written");
    const auto wrote = v3d::interchange::gltf::write(scene, "written/figure.glb", {});
    BOOST_REQUIRE(wrote.has_value());
    BOOST_TEST(std::ranges::contains(*wrote, "the cut-out figure figure is left out, and its joints are written as nodes"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
