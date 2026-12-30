/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Image.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/asset/media/tests/ChangedGlb.h>
#include <api/interchange/GltfFile.h>
#include <api/interchange/rig/Rigs.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <functional>
#include <string>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

namespace {

namespace json = boost::json;
namespace rig = v3d::animation::rig;
using v3d::interchange::GltfFile;
using v3d::interchange::rig::Rigs;
using Change = std::function<void(json::object&)>;

// the asset suite's rigs. The figure has a sleeve, node 15, which is a mesh. The other has a flag
// with a target named ripple, and a mesh linked to it
const char* const FIGURE = "rigs/figure.glb";
const char* const EFFECTS = "rigs/effects.glb";

constexpr std::size_t SLEEVE = 15;
constexpr std::size_t HEAD = 5;

/** The rigs of a fixture with its JSON changed. What they point to in the file is gone. **/
std::expected<Rigs, v3d::type::Failure> readChanged(const char* name, const Change& change) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_rigs_%%%%%%%%");
    fixtures::writeChanged(name, directory, change);
    const std::string path = (directory / fixtures::CHANGED).string();
    const std::expected<GltfFile, v3d::type::Failure> file = GltfFile::open(path);
    boost::filesystem::remove_all(directory);
    BOOST_REQUIRE_MESSAGE(file.has_value(), (file.has_value() ? std::string() : file.error().reason));
    return v3d::interchange::rig::read(file->data(), path);
}

Rigs rigsOf(const char* name, const Change& change) {
    std::expected<Rigs, v3d::type::Failure> rigs = readChanged(name, change);
    BOOST_REQUIRE_MESSAGE(rigs.has_value(), (rigs.has_value() ? std::string() : rigs.error().reason));
    BOOST_REQUIRE_EQUAL(rigs->figures.size(), 1U);
    return *rigs;
}

void refused(const char* name, const std::string& says, const Change& change) {
    const std::expected<Rigs, v3d::type::Failure> rigs = readChanged(name, change);
    BOOST_REQUIRE_MESSAGE(!rigs.has_value(), "the file was read, and should have been refused for: " << says);
    const std::string& said = rigs.error().reason;
    BOOST_TEST(said.find(says) != std::string::npos, "the refusal \"" << said << "\" does not say \"" << says << "\"");
}

json::object& nodeOf(json::object& document, std::size_t node) {
    return document["nodes"].as_array()[node].as_object();
}

json::object& fieldsOf(json::object& document, std::size_t node) {
    return nodeOf(document, node)["extensions"].as_object()["V3D_rig"].as_object();
}

json::object& rigOf(json::object& document) {
    return document["extensions"].as_object()["V3D_rig"].as_object()["rigs"].as_array()[0].as_object();
}

/** The one attachment of a rig of a type. **/
template <typename T>
const T& oneOf(const rig::Rig& held) {
    const auto found = std::ranges::find_if(held.attachments, [](const rig::Attachment& each) { return std::holds_alternative<T>(each); });
    BOOST_REQUIRE(found != held.attachments.end());
    return std::get<T>(*found);
}

/** Where a mesh's uvs are on its texture. **/
std::vector<glm::vec2> onTexture(const rig::Rig& held, const rig::attachment::Mesh& mesh) {
    const rig::Image& image = held.images[mesh.images.images[0]];
    std::vector<glm::vec2> found;
    found.reserve(mesh.uvs.size());
    for (const glm::vec2& uv : mesh.uvs) {
        found.push_back(image.min + (uv * (image.max - image.min)));
    }
    return found;
}

json::object rectangle(double left, double top, double right, double bottom) {
    return { { "min", { left, top } }, { "max", { right, bottom } } };
}

BOOST_AUTO_TEST_SUITE(rigs_test)

/** The parts of a rig are named by the file's own, and every channel of the clip is the rig's. **/
BOOST_AUTO_TEST_CASE(a_rig_says_where_its_parts_are) {
    const std::expected<GltfFile, v3d::type::Failure> file = GltfFile::open("data/rigs/figure.glb");
    BOOST_REQUIRE(file.has_value());
    BOOST_TEST(v3d::interchange::rig::listed(file->data()));
    const std::expected<Rigs, v3d::type::Failure> rigs = v3d::interchange::rig::read(file->data(), "data/rigs/figure.glb");
    BOOST_REQUIRE(rigs.has_value());
    BOOST_REQUIRE_EQUAL(rigs->figures.size(), 1U);
    const Rigs::Figure& figure = rigs->figures[0];
    BOOST_TEST(figure.joints.size() == figure.rig.joints.size());
    BOOST_TEST(figure.attachments.size() == figure.rig.attachments.size());
    BOOST_TEST(figure.images.size() == figure.rig.images.size());
    BOOST_TEST(!std::ranges::contains(figure.joints, nullptr));
    BOOST_TEST(!std::ranges::contains(figure.attachments, nullptr));
    BOOST_REQUIRE_EQUAL(rigs->embedded.size(), 1U);
    BOOST_TEST(std::ranges::all_of(figure.images, [&rigs](const cgltf_image* image) { return image == rigs->embedded.at("atlas"); }));
    BOOST_TEST(!figure.channels.empty());
    BOOST_TEST(rigs->notes.empty());
}

/** A scene's lights light a figure only when its rig says so. **/
BOOST_AUTO_TEST_CASE(a_rig_says_whether_it_is_lit) {
    BOOST_TEST(!rigsOf(FIGURE, [](json::object&) {}).figures[0].rig.lit);
    BOOST_TEST(rigsOf(FIGURE, [](json::object& document) { rigOf(document)["lit"] = true; }).figures[0].rig.lit);
    refused(FIGURE, "lit", [](json::object& document) { rigOf(document)["lit"] = "yes"; });
}

/** A target keeps its name, one without has an empty one, and a name used again is numbered. **/
BOOST_AUTO_TEST_CASE(a_mesh_names_its_targets) {
    const auto namesOf = [](const Change& change) {
        return oneOf<rig::attachment::Mesh>(rigsOf(EFFECTS, change).figures[0].rig).targetNames;
    };
    BOOST_TEST(namesOf([](json::object&) {}) == std::vector<std::string>{ "ripple" }, boost::test_tools::per_element());

    const auto named = [](const json::array& names) {
        return [names](json::object& document) {
            for (json::value& each : document["meshes"].as_array()) {
                json::object& mesh = each.as_object();
                json::object& primitive = mesh["primitives"].as_array()[0].as_object();
                if (!primitive.contains("targets")) {
                    continue;
                }
                json::array& targets = primitive["targets"].as_array();
                targets.push_back(json::value(targets[0]));
                targets.push_back(json::value(targets[0]));
                mesh["extras"].as_object()["targetNames"] = names;
                mesh["weights"] = { 0, 0, 0 };
            }
            // the clip keys one weight
            document.erase("animations");
        };
    };
    BOOST_TEST(namesOf(named({ "wave", "", "wave" })) == std::vector<std::string>({ "wave", "", "wave_1" }), boost::test_tools::per_element());
    BOOST_TEST(namesOf(named({ "", "", "" })).empty());
}

/**
 * A mesh with a rectangle shows that part of its texture, with its uvs where they were on the
 * texture. One without shows the part its uvs span.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_stands_for_a_part_of_its_image) {
    const Rigs spanned = rigsOf(FIGURE, [](json::object&) {});
    const Rigs whole = rigsOf(FIGURE, [](json::object& document) { fieldsOf(document, SLEEVE)["rectangle"] = rectangle(0.0, 0.0, 1.0, 1.0); });
    const rig::Rig& cropped = spanned.figures[0].rig;
    const rig::Rig& held = whole.figures[0].rig;
    const auto& sleeve = oneOf<rig::attachment::Mesh>(held);
    const rig::Image& image = held.images[sleeve.images.images[0]];
    BOOST_TEST((image.min == glm::vec2(0.0F) && image.max == glm::vec2(1.0F)));
    const std::vector<glm::vec2> found = onTexture(held, sleeve);
    const std::vector<glm::vec2> expected = onTexture(cropped, oneOf<rig::attachment::Mesh>(cropped));
    BOOST_REQUIRE_EQUAL(found.size(), expected.size());
    for (std::size_t point = 0; point < found.size(); point++) {
        BOOST_TEST(glm::distance(found[point], expected[point]) < 1e-5F);
    }
}

BOOST_AUTO_TEST_CASE(a_linked_mesh_stands_for_a_part_of_its_own) {
    const Rigs whole = rigsOf(EFFECTS, [](json::object& document) {
        for (std::size_t node = 0; node < document["nodes"].as_array().size(); node++) {
            if (nodeOf(document, node).contains("mesh") && fieldsOf(document, node)["type"] == "linkedMesh") {
                fieldsOf(document, node)["rectangle"] = rectangle(0.0, 0.0, 1.0, 1.0);
            }
        }
    });
    const rig::Rig& held = whole.figures[0].rig;
    const rig::Image& image = held.images[oneOf<rig::attachment::LinkedMesh>(held).images.images[0]];
    BOOST_TEST((image.min == glm::vec2(0.0F) && image.max == glm::vec2(1.0F)));
}

BOOST_AUTO_TEST_CASE(a_broken_rectangle_is_refused) {
    const auto with = [](const json::value& given) {
        return [given](json::object& document) { fieldsOf(document, SLEEVE)["rectangle"] = given; };
    };
    refused(FIGURE, "rectangle is not an object", with(json::array{ 0, 0, 1, 1 }));
    refused(FIGURE, "rectangle has no max", with(json::object{ { "min", { 0, 0 } } }));
    refused(FIGURE, "rectangle's max", with(json::object{ { "min", { 0, 0 } }, { "max", { 1 } } }));
    refused(FIGURE, "rectangle is empty", with(rectangle(0.5, 0.0, 0.5, 1.0)));
    refused(FIGURE, "rectangle does not hold all of its uvs", with(rectangle(0.0, 0.0, 0.01, 0.01)));
}

/** Two images of one name are two textures. **/
BOOST_AUTO_TEST_CASE(an_image_whose_name_is_taken_is_numbered) {
    const Rigs rigs = rigsOf(FIGURE, [](json::object& document) {
        json::array& images = document["images"].as_array();
        images.push_back(json::value(images[0]));
        document["textures"].as_array().push_back(json::object{ { "sampler", 0 }, { "source", 1 } });
        json::array& materials = document["materials"].as_array();
        materials.push_back(json::value(materials[0]));
        materials[1].as_object()["pbrMetallicRoughness"].as_object()["baseColorTexture"].as_object()["index"] = 1;
        const auto mesh = nodeOf(document, HEAD)["mesh"].to_number<std::size_t>();
        document["meshes"].as_array()[mesh].as_object()["primitives"].as_array()[0].as_object()["material"] = 1;
    });
    BOOST_TEST(rigs.embedded.size() == 2U);
    BOOST_TEST(rigs.embedded.contains("image 1"));
    BOOST_TEST(std::ranges::count(rigs.figures[0].rig.images, "image 1", &rig::Image::texture) == 1);
}

/** A model's events and constraints are in V3D_rig as well, and are no rig. **/
BOOST_AUTO_TEST_CASE(an_extension_with_no_rigs_lists_none) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_rigs_%%%%%%%%");
    const auto listed = [&directory](const Change& change) {
        fixtures::writeChanged(FIGURE, directory, change);
        const std::expected<GltfFile, v3d::type::Failure> file = GltfFile::open((directory / fixtures::CHANGED).string());
        BOOST_REQUIRE_MESSAGE(file.has_value(), (file.has_value() ? std::string() : file.error().reason));
        return v3d::interchange::rig::listed(file->data());
    };
    // the animations key what is taken away
    BOOST_TEST(!listed([](json::object& document) {
        document["extensions"].as_object()["V3D_rig"].as_object().erase("rigs");
        document.erase("animations");
    }));
    BOOST_TEST(!listed([](json::object& document) {
        document.erase("extensions");
        document.erase("animations");
    }));
    BOOST_TEST(listed([](json::object& document) { document["extensions"].as_object()["V3D_rig"].as_object()["rigs"] = 0; }));
    boost::filesystem::remove_all(directory);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
