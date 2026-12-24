/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Primitives.h>
#include <api/brep/Slots.h>
#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Node.h>
#include <api/material/Output.h>
#include <api/material/Type.h>
#include <api/material/tests/Required.h>
#include <vertical3d/src/command/Look.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/command/Pattern.h>
#include <vertical3d/src/command/Unique.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::command::Material;
using v3d::editor::command::Pattern;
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

using v3d::editor::command::Look;
using v3d::editor::scene::item::Mesh;
using Names = std::vector<std::string>;

/**
 * A scene with the materials Gold and Paint, and two cubes that share one geometry, the first of
 * them selected.
 **/
struct Pair {
    Pair() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        first(boost::make_shared<Mesh>(v3d::brep::cube())),
        second(boost::make_shared<Mesh>(first->geometry())) {
        gold = scene->add(v3d::material::Material::make("Gold"))->id;
        paint = scene->add(v3d::material::Material::make("Paint"))->id;
        first->selected(true);
        scene->add(first);
        scene->add(second);
    }

    /**
     * The name of the material each face of an item wears, and "-" for none.
     **/
    Names worn(const boost::shared_ptr<Mesh>& item) const {
        Names found;
        for (v3d::brep::Index face = 0; face < item->geometry()->faceCount(); face++) {
            const boost::shared_ptr<const v3d::material::Material> held = scene->material(item->worn(face));
            found.push_back(held ? held->name : "-");
        }
        return found;
    }

    void select(const boost::shared_ptr<Mesh>& item, const std::vector<v3d::brep::Index>& faces) const {
        item->selected(true);
        scene->components().clear(item->id());
        for (const v3d::brep::Index face : faces) {
            scene->components().select(item->id(), v3d::editor::scene::item::Component::Face, face, true);
        }
    }

    /**
     * Run a command that must be made and must change something. An undo has to put back what both
     * items wore, and a redo what they wear now.
     **/
    void run(const Look::Made& made) const {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        BOOST_REQUIRE(!(*made)->empty());
        const v3d::brep::BRep before = *first->geometry();
        const std::vector<Names> wore{ worn(first), worn(second) };
        (*made)->redo();
        const v3d::brep::BRep after = *first->geometry();
        const std::vector<Names> wears{ worn(first), worn(second) };
        (*made)->undo();
        BOOST_CHECK((std::vector<Names>{ worn(first), worn(second) } == wore));
        BOOST_CHECK(first->geometry()->slots() == before.slots());
        BOOST_CHECK(first->geometry()->attributes() == before.attributes());
        (*made)->redo();
        BOOST_CHECK((std::vector<Names>{ worn(first), worn(second) } == wears));
        BOOST_CHECK(first->geometry()->slots() == after.slots());
        BOOST_CHECK(first->geometry()->attributes() == after.attributes());
        BOOST_CHECK(first->geometry() == second->geometry());
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<Mesh> first;
    boost::shared_ptr<Mesh> second;
    v3d::material::Id gold;
    v3d::material::Id paint;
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

/**
 * Deleting a material takes it off every slot that had it, and undoing the deletion puts it back on
 * those alone.
 **/
BOOST_FIXTURE_TEST_CASE(deleting_a_material_empties_its_slots, Pair) {
    run(Look::assign(scene, { first, second }, gold));
    select(first, { 2 });
    run(Look::assignFaces(scene, paint));
    const Names before = worn(first);

    const Material::Made made = Material::remove(scene, gold);
    BOOST_REQUIRE(made.has_value());
    (*made)->redo();
    BOOST_CHECK((worn(first) == Names{ "-", "-", "Paint", "-", "-", "-" }));
    BOOST_CHECK(scene->wearing(gold).empty());
    BOOST_CHECK_EQUAL(first->materials().size(), 1U);
    BOOST_CHECK(second->materials().empty());
    (*made)->undo();
    BOOST_CHECK(worn(first) == before);
    BOOST_CHECK((worn(second) == Names(6, "Gold")));
    (*made)->redo();
    BOOST_CHECK((worn(second) == Names(6, "-")));

    // an edit of a material leaves it on its slots
    const Material::Made renamed = Material::rename(scene, paint, "Lacquer");
    BOOST_REQUIRE(renamed.has_value());
    (*renamed)->redo();
    BOOST_CHECK_EQUAL(worn(first)[2], "Lacquer");
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE(look_test)

/**
 * An item wears a material on every face, and the item that shares its geometry does not.
 **/
BOOST_FIXTURE_TEST_CASE(an_item_is_given_a_material, Pair) {
    const Look::Made made = Look::assign(scene, { first }, gold);
    BOOST_REQUIRE(made.has_value());
    BOOST_CHECK_EQUAL((*made)->name(), "assign material");
    BOOST_CHECK((worn(first) == Names(6, "-")));
    run(made);
    BOOST_CHECK((worn(first) == Names(6, "Gold")));
    BOOST_CHECK((worn(second) == Names(6, "-")));
    BOOST_CHECK((first->geometry()->slots() == Names{ "Gold" }));

    // the second wears another through the same slot, and the geometry does not change
    const std::uint64_t changes = first->geometry()->changes();
    const Look::Made other = Look::assign(scene, { second }, paint);
    BOOST_REQUIRE(other.has_value());
    (*other)->redo();
    BOOST_CHECK_EQUAL(first->geometry()->changes(), changes);
    BOOST_CHECK((worn(first) == Names(6, "Gold")));
    BOOST_CHECK((worn(second) == Names(6, "Paint")));

    // the same again changes nothing
    const Look::Made same = Look::assign(scene, { first }, gold);
    BOOST_REQUIRE(same.has_value());
    BOOST_CHECK((*same)->empty());

    run(Look::assign(scene, { first }, v3d::material::Id()));
    BOOST_CHECK((worn(first) == Names(6, "-")));
    BOOST_CHECK((worn(second) == Names(6, "Paint")));
}

/**
 * An item given a material wears it on faces of every slot and of none, and each face stays in the
 * slot it was in.
 **/
BOOST_FIXTURE_TEST_CASE(an_item_keeps_its_slots, Pair) {
    select(first, { 0 });
    run(Look::assignFaces(scene, gold));
    BOOST_CHECK((worn(first) == Names{ "Gold", "-", "-", "-", "-", "-" }));
    run(Look::assign(scene, { first }, paint));
    BOOST_CHECK((worn(first) == Names(6, "Paint")));
    BOOST_CHECK((first->geometry()->slots() == Names{ "Gold", "Paint" }));
    BOOST_CHECK(v3d::brep::slotOf(*first->geometry(), 0) == 0U);
    BOOST_CHECK(v3d::brep::slotOf(*first->geometry(), 1) == 1U);
    BOOST_CHECK((worn(second) == Names(6, "-")));
}

/**
 * Faces given a material leave the rest of the item, and every face of the item that shares the
 * geometry, wearing what they did.
 **/
BOOST_FIXTURE_TEST_CASE(faces_are_given_a_material, Pair) {
    run(Look::assign(scene, { first }, gold));
    run(Look::assign(scene, { second }, paint));
    select(first, { 1, 4 });
    run(Look::assignFaces(scene, paint));
    BOOST_CHECK((worn(first) == Names{ "Gold", "Paint", "Gold", "Gold", "Paint", "Gold" }));
    BOOST_CHECK((worn(second) == Names(6, "Paint")));
    BOOST_CHECK((first->geometry()->slots() == Names{ "Gold", "Paint" }));
    BOOST_CHECK(scene->components().selected(first->id(), v3d::editor::scene::item::Component::Face, 4));

    // another face goes into the slot that is there, since the second item wears Paint in both
    select(first, { 1, 5 });
    run(Look::assignFaces(scene, paint));
    BOOST_CHECK((worn(first) == Names{ "Gold", "Paint", "Gold", "Gold", "Paint", "Paint" }));
    BOOST_CHECK_EQUAL(first->geometry()->slots().size(), 2U);

    // and back again
    select(first, { 1, 4, 5 });
    run(Look::assignFaces(scene, gold));
    BOOST_CHECK((worn(first) == Names(6, "Gold")));
    BOOST_CHECK((worn(second) == Names(6, "Paint")));
}

/**
 * Faces of two slots do not go into one slot when another item wears something else in each.
 **/
BOOST_FIXTURE_TEST_CASE(a_sharing_item_keeps_two_materials, Pair) {
    run(Look::assign(scene, { second }, gold));
    second->selected(true);
    first->selected(false);
    select(second, { 0 });
    run(Look::assignFaces(scene, paint));
    const Names kept{ "Paint", "Gold", "Gold", "Gold", "Gold", "Gold" };
    BOOST_CHECK(worn(second) == kept);
    second->selected(false);

    const v3d::material::Id glass = scene->add(v3d::material::Material::make("Glass"))->id;
    select(first, { 0, 1 });
    run(Look::assignFaces(scene, glass));
    BOOST_CHECK((worn(first) == Names{ "Glass", "Glass", "-", "-", "-", "-" }));
    BOOST_CHECK(worn(second) == kept);

    // the whole of a slot's faces keep their slot, and a new slot has a name of its own
    BOOST_CHECK((first->geometry()->slots() == Names{ "Gold", "Paint", "Glass" }));
    run(Look::assignFaces(scene, v3d::material::Id()));
    BOOST_CHECK((worn(first) == Names(6, "-")));
    BOOST_CHECK(worn(second) == kept);
}

/**
 * Two selected items that share a geometry each dress the faces selected on it.
 **/
BOOST_FIXTURE_TEST_CASE(two_sharing_items_dress_their_own_faces, Pair) {
    select(first, { 0, 1 });
    select(second, { 1, 2 });
    run(Look::assignFaces(scene, gold));
    BOOST_CHECK((worn(first) == Names{ "Gold", "Gold", "-", "-", "-", "-" }));
    BOOST_CHECK((worn(second) == Names{ "-", "Gold", "Gold", "-", "-", "-" }));
}

/**
 * Faces with no material need no slot, unless an item that shares them wears one there.
 **/
BOOST_FIXTURE_TEST_CASE(faces_lose_their_material, Pair) {
    run(Look::assign(scene, { first }, gold));
    select(first, { 3 });
    run(Look::assignFaces(scene, v3d::material::Id()));
    BOOST_CHECK((worn(first) == Names{ "Gold", "Gold", "Gold", "-", "Gold", "Gold" }));
    BOOST_CHECK((first->geometry()->slots() == Names{ "Gold" }));

    run(Look::assign(scene, { second }, paint));
    select(first, { 4 });
    run(Look::assignFaces(scene, v3d::material::Id()));
    BOOST_CHECK((worn(first) == Names{ "Gold", "Gold", "Gold", "-", "-", "Gold" }));
    BOOST_CHECK((worn(second) == Names(6, "Paint")));
}

/**
 * A slot renamed keeps its material on each item, and one removed leaves its faces with none on
 * each and the faces of the others with theirs.
 **/
BOOST_FIXTURE_TEST_CASE(a_slot_is_renamed_and_removed, Pair) {
    run(Look::assign(scene, { first, second }, gold));
    select(first, { 0 });
    run(Look::assignFaces(scene, paint));
    const Names before = worn(first);

    run(Look::renameSlot(scene, first, { .slot = "Gold", .name = "Paint" }));
    BOOST_CHECK((first->geometry()->slots() == Names{ "Paint.001", "Paint" }));
    BOOST_CHECK(worn(first) == before);
    BOOST_CHECK((worn(second) == Names(6, "Gold")));
    const Look::Made same = Look::renameSlot(scene, first, { .slot = "Paint", .name = "Paint" });
    BOOST_REQUIRE(same.has_value());
    BOOST_CHECK((*same)->empty());
    BOOST_CHECK(!Look::renameSlot(scene, first, { .slot = "Paint", .name = "" }).has_value());

    run(Look::removeSlot(scene, second, "Paint.001"));
    BOOST_CHECK((worn(first) == Names{ "Paint", "-", "-", "-", "-", "-" }));
    BOOST_CHECK((worn(second) == Names{ "Gold", "-", "-", "-", "-", "-" }));
    BOOST_CHECK_EQUAL(second->materials().size(), 1U);
    BOOST_CHECK(!Look::removeSlot(scene, first, "Gold").has_value());
    BOOST_CHECK(!Look::removeSlot(scene, nullptr, "Paint").has_value());
}

/**
 * An assignment with nothing to dress, or nothing to dress it in, is refused and changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(an_assignment_is_refused, Pair) {
    const auto refused = [](const Look::Made& made, const std::string& reason) {
        BOOST_REQUIRE(!made.has_value());
        BOOST_CHECK_EQUAL(made.error().reason, reason);
    };
    refused(Look::assign(scene, { boost::make_shared<v3d::editor::scene::item::Group>() }, gold), "a material is assigned to meshes, and none was given");
    refused(Look::assign(scene, { first }, v3d::material::Id::make()), "the scene has no such material");
    refused(Look::assignFaces(scene, v3d::material::Id::make()), "the scene has no such material");
    refused(Look::assignFaces(scene, gold), "no face is selected");

    // a layer of the slots' name that holds something else is kept
    std::ignore = first->geometry()->attributes().add(v3d::brep::Attributes::MATERIAL, v3d::brep::Domain::Point, v3d::brep::Type::Float,
        first->geometry()->vertexCount());
    refused(Look::assign(scene, { first }, gold), "the mesh's material attribute is of another domain or type");
    BOOST_CHECK(first->geometry()->slots().empty());
    BOOST_CHECK(first->materials().empty());
}

/**
 * An item given geometry of its own wears what it did, and a change to either geometry's slots
 * leaves the other's.
 **/
BOOST_FIXTURE_TEST_CASE(make_unique_keeps_materials, Pair) {
    run(Look::assign(scene, { first, second }, gold));
    select(first, { 0 });
    run(Look::assignFaces(scene, paint));
    const Names before = worn(first);
    v3d::editor::command::Unique unique(scene, { first });
    unique.redo();
    BOOST_REQUIRE(first->geometry() != second->geometry());
    BOOST_CHECK(worn(first) == before);
    BOOST_CHECK((worn(second) == Names(6, "Gold")));

    const Look::Made removed = Look::removeSlot(scene, first, "Gold");
    BOOST_REQUIRE(removed.has_value());
    (*removed)->redo();
    BOOST_CHECK((worn(second) == Names(6, "Gold")));
    (*removed)->undo();
    unique.undo();
    BOOST_CHECK(first->geometry() == second->geometry());
    BOOST_CHECK(worn(first) == before);
}

/**
 * A pattern node takes its definition's category for a name, or the one given made into letters,
 * digits and underscores, with a number when another has it. A displacement's definition gives the
 * material that shader, once.
 **/
BOOST_FIXTURE_TEST_CASE(a_node_is_added, Gilded) {
    const v3d::material::Material before = held();
    const Material::Made first = Pattern::add(scene, id, { .definition = "ND_noise3d_color3", .position = glm::vec2(-1.0F, 2.0F) });
    BOOST_REQUIRE_MESSAGE(first.has_value(), (first ? std::string() : first.error().reason));
    BOOST_CHECK_EQUAL((*first)->name(), "add node noise3d");
    (*first)->redo();
    BOOST_CHECK(held().nodes.at("noise3d") ==
        (v3d::material::Node{ .definition = "ND_noise3d_color3", .position = glm::vec2(-1.0F, 2.0F) }));
    const Material::Made second = Pattern::add(scene, id, { .definition = "ND_noise3d_float", .name = "noise" });
    BOOST_REQUIRE(second.has_value());
    (*second)->redo();
    BOOST_CHECK(held().nodes.contains("noise2"));
    const Material::Made odd = Pattern::add(scene, id, { .definition = "ND_noise3d_float", .name = "2 fine-grain" });
    BOOST_REQUIRE(odd.has_value());
    (*odd)->redo();
    BOOST_CHECK(held().nodes.contains("_2_fine_grain"));
    const Material::Made raised = Pattern::add(scene, id, { .definition = "ND_displacement_float" });
    BOOST_REQUIRE(raised.has_value());
    BOOST_CHECK_EQUAL((*raised)->name(), "add displacement");
    (*raised)->redo();
    BOOST_CHECK_EQUAL(required(held().displacement).definition, "ND_displacement_float");

    const auto refused = [this](const std::string& definition, const std::string& reason) {
        const Material::Made made = Pattern::add(scene, id, { .definition = definition });
        BOOST_REQUIRE(!made.has_value());
        BOOST_CHECK_MESSAGE(made.error().reason.find(reason) != std::string::npos, made.error().reason);
    };
    refused("ND_displacement_vector3", "has a displacement already");
    refused("ND_no_such_node", "has no definition ND_no_such_node");
    refused("ND_oren_nayar_diffuse_bsdf", "gives nothing an input of a material takes");
    for (const Material::Made& each : { raised, odd, second, first }) {
        (*each)->undo();
    }
    BOOST_CHECK(held() == before);
}

/**
 * A link is refused when its ends are of two types, when a node would read itself, and when the
 * input is one value over the surface. One change takes a link off one input and puts it on
 * another.
 **/
BOOST_FIXTURE_TEST_CASE(nodes_are_linked, Gilded) {
    const auto feed = [this](const Material::Address& to, const std::string& from) { return Pattern::link(scene, id, { .fed = to, .from = { .node = from } }); };
    const auto refused = [](const Material::Made& made, const std::string& reason) {
        BOOST_REQUIRE(!made.has_value());
        BOOST_CHECK_MESSAGE(made.error().reason.find(reason) != std::string::npos, made.error().reason);
    };
    const auto run = [](const Material::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    };
    run(Pattern::add(scene, id, { .definition = "ND_position_vector3", .name = "where" }));
    run(Pattern::add(scene, id, { .definition = "ND_multiply_float", .name = "times" }));
    run(feed({ .owner = Owner::Node, .node = "noise", .input = "position" }, "where"));
    run(feed({ .owner = Owner::Node, .node = "times", .input = "in1" }, "noise"));
    run(feed({ .input = "specular_roughness" }, "times"));
    refused(feed({ .input = "base_color" }, "times"), "base_color");
    refused(feed({ .owner = Owner::Node, .node = "times", .input = "in2" }, "times"), "times");
    refused(feed({ .input = "geometry_thin_walled" }, "noise"), "geometry_thin_walled");
    refused(feed({ .input = "coat_weight" }, "gone"), "gone");
    refused(feed({ .owner = Owner::Node, .node = "gone", .input = "in1" }, "noise"), "no node gone");
    // a constant of another type than the node takes is refused too
    refused(Material::set(scene, id, { .owner = Owner::Node, .node = "times", .input = "in2" },
        v3d::material::Constant{ .type = v3d::material::Type::Color3, .value = glm::vec3(1.0F) }), "in2");

    const v3d::material::Material before = held();
    const Material::Made moved = Pattern::link(scene, id,
        { .cleared = { { .input = "specular_roughness" } }, .fed = Material::Address{ .input = "coat_roughness" }, .from = { .node = "times" } });
    run(moved);
    BOOST_CHECK(!required(held().surface).inputs.contains("specular_roughness"));
    BOOST_CHECK(required(held().surface).inputs.at("coat_roughness") == v3d::material::Input(v3d::material::Output{ .node = "times" }));
    (*moved)->undo();
    BOOST_CHECK(held() == before);
}

/**
 * A deleted node leaves what read it at its default, and undo joins it again. A renamed one is read
 * by its new name. The surface is kept.
 **/
BOOST_FIXTURE_TEST_CASE(nodes_are_deleted_renamed_and_moved, Gilded) {
    const auto run = [](const Material::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    };
    run(Pattern::add(scene, id, { .definition = "ND_displacement_float" }));
    run(Pattern::link(scene, id, { .fed = Material::Address{ .owner = Owner::Displacement, .input = "displacement" }, .from = { .node = "noise" } }));
    run(Pattern::link(scene, id, { .fed = Material::Address{ .input = "specular_roughness" }, .from = { .node = "noise" } }));
    const v3d::material::Material before = held();

    const Material::Made renamed = Pattern::rename(scene, id, "noise", "bumps");
    run(renamed);
    BOOST_CHECK(!held().nodes.contains("noise"));
    BOOST_CHECK_EQUAL(std::get<v3d::material::Output>(required(held().displacement).inputs.at("displacement")).node, "bumps");
    BOOST_CHECK_EQUAL(std::get<v3d::material::Output>(required(held().surface).inputs.at("specular_roughness")).node, "bumps");
    (*renamed)->undo();
    BOOST_CHECK(held() == before);
    const Material::Made same = Pattern::rename(scene, id, "noise", "noise");
    BOOST_REQUIRE(same.has_value());
    BOOST_CHECK((*same)->empty());
    BOOST_CHECK(!Pattern::rename(scene, id, "gone", "bumps").has_value());
    BOOST_CHECK(!Pattern::rename(scene, id, "noise", "").has_value());

    const Material::Made moved = Pattern::move(scene, id, { { .node = { .owner = Owner::Node, .node = "noise" }, .position = glm::vec2(-1.0F) },
        { .node = { .owner = Owner::Surface }, .position = glm::vec2(3.0F) } });
    run(moved);
    BOOST_CHECK(held().nodes.at("noise").position == glm::vec2(-1.0F));
    BOOST_CHECK(required(held().surface).position == glm::vec2(3.0F));
    (*moved)->undo();
    BOOST_CHECK(!Pattern::move(scene, id, { { .node = { .owner = Owner::Volume } } }).has_value());

    const Material::Made removed = Pattern::remove(scene, id, { { .owner = Owner::Node, .node = "noise" } });
    BOOST_CHECK_EQUAL((*removed)->name(), "delete node noise");
    run(removed);
    BOOST_CHECK(held().nodes.empty());
    BOOST_CHECK(required(held().displacement).inputs.empty());
    BOOST_CHECK_EQUAL(required(held().surface).inputs.size(), 1U);
    (*removed)->undo();
    BOOST_CHECK(held() == before);
    run(Pattern::remove(scene, id, { { .owner = Owner::Displacement } }));
    BOOST_CHECK(!held().displacement.has_value());
    BOOST_CHECK(!Pattern::remove(scene, id, { { .owner = Owner::Surface } }).has_value());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
