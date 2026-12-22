/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Node.h>
#include <api/material/Output.h>
#include <api/material/Type.h>
#include <api/material/tests/Required.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/scene/Scene.h>

#include <limits>
#include <optional>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::command::Material;
using Owner = Material::Address::Owner;
using v3d::material::test::required;

/**
 * A scene that holds one material, Gold, with its metalness set and one pattern node.
 **/
struct Gilded {
    Gilded() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()) {
        v3d::material::Material made = v3d::material::Material::make("Gold");
        required(made.surface).inputs["base_metalness"] = v3d::material::Constant{ .type = v3d::material::Type::Float, .value = 1.0F };
        made.nodes["noise"] = v3d::material::Node{ .definition = "ND_noise3d_float" };
        id = scene->add(made)->id;
    }

    v3d::material::Material held() const {
        return *scene->material(id);
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    v3d::material::Id id;
};

v3d::material::Input number(float value) {
    return v3d::material::Constant{ .type = v3d::material::Type::Float, .value = value };
}

BOOST_AUTO_TEST_SUITE(material_command_test)

/**
 * A new material is OpenPBR with nothing set, and comes back with its id after an undo.
 **/
BOOST_FIXTURE_TEST_CASE(create_is_undone, Gilded) {
    const boost::shared_ptr<Material> command = Material::create(scene, "Gold");
    BOOST_CHECK_EQUAL(command->name(), "create material");
    BOOST_CHECK(!command->empty());
    BOOST_CHECK_EQUAL(scene->materials().size(), 1U);
    command->redo();
    BOOST_REQUIRE(scene->material(command->id()));
    const v3d::material::Material made = *scene->material(command->id());
    BOOST_CHECK_EQUAL(made.name, "Gold.001");
    BOOST_REQUIRE(made.surface.has_value());
    BOOST_CHECK(required(made.surface).inputs.empty());
    command->undo();
    BOOST_CHECK_EQUAL(scene->materials().size(), 1U);
    BOOST_CHECK(!scene->material(command->id()));
    command->redo();
    BOOST_CHECK(*scene->material(made.id) == made);
}

/**
 * A copy has what its original holds, with a name and an id of its own.
 **/
BOOST_FIXTURE_TEST_CASE(duplicate_is_undone, Gilded) {
    const Material::Made command = Material::duplicate(scene, id);
    BOOST_REQUIRE(command.has_value());
    (*command)->redo();
    BOOST_REQUIRE((*command)->id() != id);
    v3d::material::Material copy = *scene->material((*command)->id());
    BOOST_CHECK_EQUAL(copy.name, "Gold.001");
    copy.id = id;
    copy.name = "Gold";
    BOOST_CHECK(copy == held());
    (*command)->undo();
    BOOST_CHECK_EQUAL(scene->materials().size(), 1U);
    BOOST_CHECK(scene->material(id));
}

/**
 * A rename keeps the id. A name another material has takes a number, and the name the material has
 * already changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(rename_is_undone, Gilded) {
    scene->add(v3d::material::Material::make("Paint"));
    const Material::Made command = Material::rename(scene, id, "Paint");
    BOOST_REQUIRE(command.has_value());
    (*command)->redo();
    BOOST_CHECK_EQUAL(held().name, "Paint.001");
    (*command)->undo();
    BOOST_CHECK_EQUAL(held().name, "Gold");

    const Material::Made same = Material::rename(scene, id, "Gold");
    BOOST_REQUIRE(same.has_value());
    BOOST_CHECK((*same)->empty());
}

/**
 * A deleted material comes back whole, with its id.
 **/
BOOST_FIXTURE_TEST_CASE(delete_is_undone, Gilded) {
    const v3d::material::Material before = held();
    const Material::Made command = Material::remove(scene, id);
    BOOST_REQUIRE(command.has_value());
    BOOST_CHECK((*command)->id() == id);
    (*command)->redo();
    BOOST_CHECK(scene->materials().empty());
    (*command)->undo();
    BOOST_REQUIRE(scene->material(id));
    BOOST_CHECK(held() == before);
}

/**
 * An input is set and cleared on a shader and on a node, and undo gives back what fed it or that
 * nothing did.
 **/
BOOST_FIXTURE_TEST_CASE(an_input_set_is_undone, Gilded) {
    const v3d::material::Material before = held();
    const Material::Made fed = Material::set(scene, id, { .owner = Owner::Surface, .input = "specular_roughness" },
        v3d::material::Output{ .node = "noise" });
    BOOST_REQUIRE(fed.has_value());
    BOOST_CHECK_EQUAL((*fed)->name(), "set specular_roughness");
    (*fed)->redo();
    BOOST_CHECK(required(held().surface).inputs.at("specular_roughness") == v3d::material::Input(v3d::material::Output{ .node = "noise" }));
    BOOST_CHECK_EQUAL(required(held().surface).inputs.size(), 2U);

    const Material::Made node = Material::set(scene, id, { .owner = Owner::Node, .node = "noise", .input = "amplitude" },
        v3d::material::Attribute{ .name = "wear" });
    BOOST_REQUIRE(node.has_value());
    (*node)->redo();
    BOOST_CHECK(held().nodes.at("noise").inputs.contains("amplitude"));
    (*node)->undo();
    (*fed)->undo();
    BOOST_CHECK(held() == before);

    const Material::Made cleared = Material::set(scene, id, { .input = "base_metalness" }, std::nullopt);
    BOOST_REQUIRE(cleared.has_value());
    BOOST_CHECK_EQUAL((*cleared)->name(), "clear base_metalness");
    (*cleared)->redo();
    BOOST_CHECK(required(held().surface).inputs.empty());
    (*cleared)->undo();
    BOOST_CHECK(held() == before);

    // an input set to what feeds it already changes nothing, and neither does clearing one not set
    const Material::Made same = Material::set(scene, id, { .input = "base_metalness" }, number(1.0F));
    BOOST_REQUIRE(same.has_value());
    BOOST_CHECK((*same)->empty());
    const Material::Made unset = Material::set(scene, id, { .input = "coat_weight" }, std::nullopt);
    BOOST_REQUIRE(unset.has_value());
    BOOST_CHECK((*unset)->empty());
}

/**
 * An input the material cannot take is refused with the reason, and a fault it has already does
 * not stop another input being set.
 **/
BOOST_FIXTURE_TEST_CASE(an_unsound_input_is_refused, Gilded) {
    const auto refused = [this](const Material::Address& address, const v3d::material::Input& input, const std::string& reason) {
        const Material::Made made = Material::set(scene, id, address, input);
        BOOST_REQUIRE(!made.has_value());
        BOOST_CHECK_MESSAGE(made.error().reason.find(reason) != std::string::npos, made.error().reason);
    };
    refused({ .input = "base_metalness" }, number(2.0F), "above its greatest");
    refused({ .input = "base_metalness" }, number(std::numeric_limits<float>::quiet_NaN()), "not finite");
    refused({ .input = "base_color" }, number(1.0F), "OpenPBR's is a color3");
    refused({ .input = "shininess" }, number(1.0F), "not an input of OpenPBR");
    refused({ .input = "base_metalness" }, v3d::material::Output{ .node = "marble" }, "which the material does not have");
    refused({ .input = "" }, number(1.0F), "by its name");
    refused({ .owner = Owner::Volume, .input = "density" }, number(1.0F), "has no volume");
    refused({ .owner = Owner::Displacement, .input = "scale" }, number(1.0F), "has no displacement");
    refused({ .owner = Owner::Node, .node = "marble", .input = "scale" }, number(1.0F), "has no node marble");

    v3d::material::Material faulty = held();
    required(faulty.surface).inputs["base_metalness"] = number(2.0F);
    scene->replace(faulty);
    BOOST_CHECK(Material::set(scene, id, { .input = "coat_weight" }, number(1.0F)).has_value());
}

/**
 * A change to a material the scene does not hold is refused.
 **/
BOOST_FIXTURE_TEST_CASE(a_missing_material_is_refused, Gilded) {
    const v3d::material::Id gone = v3d::material::Id::make();
    BOOST_CHECK(!Material::duplicate(scene, gone).has_value());
    BOOST_CHECK(!Material::rename(scene, gone, "Paint").has_value());
    BOOST_CHECK(!Material::remove(scene, gone).has_value());
    BOOST_CHECK(!Material::set(scene, gone, { .input = "base_metalness" }, number(1.0F)).has_value());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
