/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Index.h>
#include <api/brep/Vertex.h>
#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <api/type/Transform.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/rig/ChainCommands.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/tests/support/Limb.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json/object.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::scene::item::Joint;
using v3d::editor::test::apart;

/** How far a point may be from where it was and still be there. **/
constexpr float STILL = 2e-5F;

/**
 * The chain commands in a table and bound into a runtime, over a document holding a posed arm and
 * the sleeve bound to it. Nothing is written to its project.
 **/
struct Desk {
    Desk() :
        table(&commands, []() {}),
        scripting(&table),
        chains({ .reporter = reporter, .tools = tools, .document = document }) {
        chains.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, boost::filesystem::temp_directory_path() / "v3d_chain_commands");
        std::ignore = tools.make(document, reporter.logger, [this](const std::string& reason) { std::ignore = reporter.refuse(reason); });
        limb = boost::make_shared<v3d::editor::test::Limb>(document->scene());
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    std::string refused(const std::string& name, const boost::json::object& given) {
        const Ran ran = table.run(name, given);
        return ran ? std::string() : ran.error().reason;
    }

    boost::shared_ptr<Joint> joint(const std::string& name) const {
        const boost::shared_ptr<Joint> found = v3d::editor::scene::item::as<Joint>(document->scene()->named(name));
        BOOST_REQUIRE_MESSAGE(found, "no joint " << name);
        return found;
    }

    std::string above(const std::string& name) const {
        const boost::shared_ptr<v3d::editor::scene::item::Item> parent = document->scene()->parent(document->scene()->named(name)->id());
        return parent ? parent->name() : std::string();
    }

    glm::mat4 world(const std::string& name) const {
        return document->scene()->evaluate().placed(document->scene()->named(name)->id()).world;
    }

    glm::vec3 at(const std::string& name) const {
        return { world(name)[3] };
    }

    /** Every item with its parent, what a joint holds, and what the skin follows, in words. **/
    std::string look() const {
        std::ostringstream made;
        const auto words = [&made](const v3d::type::Transform& each) {
            const glm::mat4 matrix = each.matrix();
            for (glm::length_t column = 0; column < 4; column++) {
                for (glm::length_t row = 0; row < 3; row++) {
                    made << " " << (std::round(matrix[column][row] * 1000.0F) / 1000.0F) + 0.0F;
                }
            }
        };
        for (const boost::shared_ptr<v3d::editor::scene::item::Item>& each : document->scene()->items()) {
            made << each->name() << " beneath " << above(each->name());
            words(each->placement());
            if (const boost::shared_ptr<Joint> joint = v3d::editor::scene::item::as<Joint>(each)) {
                made << " from";
                words(joint->rest());
                made << " " << v3d::editor::scene::item::name(joint->axis()) << " " << std::round(joint->length() * 1000.0F);
            }
            made << "\n";
        }
        for (const auto& bind : limb->sleeve->deformers().deformers().front().skinning.binds) {
            made << bind.group << " " << bind.joint;
            for (glm::length_t column = 0; column < 4; column++) {
                made << " " << std::round(glm::length(bind.matrix[column]) * 1000.0F);
            }
            made << "\n";
        }
        return made.str();
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Tools tools;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::rig::ChainCommands chains;
    boost::shared_ptr<v3d::editor::test::Limb> limb;
};

/**
 * Two desks that the same steps are taken on, one by the command table and one by a script.
 **/
struct Both {
    /**
     * Run a command from the table, and the line it is listed as from a script. Both make the same
     * scene, in one change that undo takes back whole and redo makes again.
     **/
    void step(const std::string& name, const boost::json::object& given) {
        const std::string was = ran.look();
        const std::vector<glm::vec3> stood = ran.limb->points();
        const std::size_t depth = ran.document->history()->undoDepth();
        const Ran done = ran.table.run(name, given);
        BOOST_REQUIRE_MESSAGE(done.has_value(), name << " " << (done ? std::string() : done.error().reason));
        const std::string line = ran.table.journal()->entries()[ran.table.journal()->entries().size() - 2].text;
        scripted.scripting.line(line);
        BOOST_TEST_CONTEXT(line) {
            const std::string is = ran.look();
            BOOST_CHECK_EQUAL(scripted.look(), is);
            BOOST_CHECK(is != was);
            BOOST_CHECK_EQUAL(ran.document->history()->undoDepth(), depth + 1);
            const std::vector<glm::vec3> stands = ran.limb->points();
            std::ignore = ran.document->undo();
            BOOST_CHECK_EQUAL(ran.look(), was);
            BOOST_CHECK(ran.limb->points() == stood);
            std::ignore = ran.document->redo();
            BOOST_CHECK_EQUAL(ran.look(), is);
            BOOST_CHECK(ran.limb->points() == stands);
        }
    }

    Desk ran;
    Desk scripted;
};

BOOST_AUTO_TEST_SUITE(chain_commands_test)

/**
 * A joint put between two stands on the line between them, turned as the upper one is. The lower
 * one stays, the upper bone ends at the new joint, and the sleeve does not move.
 **/
BOOST_FIXTURE_TEST_CASE(a_joint_is_inserted_between_two, Both) {
    const std::vector<glm::vec3> shown = ran.limb->points();
    const glm::vec3 shoulder = ran.at("shoulder.L");
    const glm::vec3 elbow = ran.at("elbow.L");
    const glm::mat4 lower = ran.world("elbow.L");
    step("joint::insert", { { "item", "elbow.L" }, { "at", 0.25 } });
    BOOST_CHECK_EQUAL(ran.above("Joint"), "shoulder.L");
    BOOST_CHECK_EQUAL(ran.above("elbow.L"), "Joint");
    BOOST_CHECK_SMALL(glm::distance(ran.at("Joint"), glm::mix(shoulder, elbow, 0.25F)), STILL);
    BOOST_CHECK_SMALL(glm::distance(ran.world("elbow.L")[3], lower[3]) + glm::distance(ran.world("elbow.L")[0], lower[0]), STILL);
    BOOST_CHECK_CLOSE(ran.joint("shoulder.L")->length(), 0.5F, 1e-3F);
    BOOST_CHECK_CLOSE(ran.joint("Joint")->length(), 1.5F, 1e-3F);
    BOOST_CHECK_SMALL(apart(ran.limb->points(), shown), STILL);
    // its own numbers are what they were, so its keys give what they gave
    BOOST_CHECK(ran.joint("elbow.L")->placement().rotation == v3d::editor::test::Limb::turn(35.0F));

    BOOST_CHECK_EQUAL(ran.refused("joint::insert", { { "item", "elbow.L" }, { "at", 1.0 } }),
        "insert joint: the place is above 0 and below 1, along the line from one joint to the other");
    BOOST_CHECK_EQUAL(ran.refused("joint::insert", { { "item", "spine" } }), "insert joint: spine is not directly beneath a joint of its kind");
}

/**
 * What was beneath a removed joint goes beneath its parent and stays. The weights that followed it
 * follow that parent, so the posed sleeve does not move.
 **/
BOOST_FIXTURE_TEST_CASE(a_removed_joint_leaves_what_was_beneath_it, Both) {
    const std::vector<glm::vec3> shown = ran.limb->points();
    const glm::mat4 lower = ran.world("wrist.L");
    step("joint::remove", { { "items", { "elbow.L" } } });
    BOOST_CHECK(!ran.document->scene()->named("elbow.L"));
    BOOST_CHECK_EQUAL(ran.above("wrist.L"), "shoulder.L");
    BOOST_CHECK_SMALL(glm::distance(ran.world("wrist.L")[3], lower[3]), STILL);
    BOOST_CHECK_SMALL(apart(ran.limb->points(), shown), STILL);
    const auto& binds = ran.limb->sleeve->deformers().deformers().front().skinning.binds;
    BOOST_REQUIRE_EQUAL(binds.size(), 3U);
    BOOST_CHECK_EQUAL(binds[1].group, "elbow.L");
    BOOST_CHECK_EQUAL(binds[1].joint, ran.limb->shoulder->documentId());
    // what the shoulder now moves is what the elbow moved
    ran.limb->shoulder->translation(glm::vec3(0.0F, 0.0F, 5.0F));
    BOOST_CHECK_CLOSE(ran.limb->points()[5].z - shown[5].z, 5.0F, 0.01F);

    // several go at once, the one above another among them
    ran.limb->shoulder->translation(glm::vec3(0.0F));
    std::ignore = ran.document->undo();
    std::ignore = scripted.document->undo();
    step("joint::remove", { { "items", { "shoulder.L", "elbow.L" } } });
    BOOST_CHECK_EQUAL(ran.above("wrist.L"), "spine");
    BOOST_CHECK_SMALL(apart(ran.limb->points(), shown), STILL);
}

/**
 * A joint is put beneath another where it stands, or moved to the end of the other's bone with what
 * is beneath it. The sleeve stays as it is either way.
 **/
BOOST_FIXTURE_TEST_CASE(a_joint_is_connected_to_another, Both) {
    const std::vector<glm::vec3> shown = ran.limb->points();
    const glm::vec3 elbow = ran.at("elbow.L");
    const glm::vec3 across = ran.at("wrist.L") - elbow;
    step("joint::connect", { { "item", "elbow.L" }, { "to", "spine" } });
    BOOST_CHECK_EQUAL(ran.above("elbow.L"), "spine");
    BOOST_CHECK_SMALL(glm::distance(ran.at("elbow.L"), elbow), STILL);
    BOOST_CHECK_SMALL(apart(ran.limb->points(), shown), STILL);
    step("joint::connect", { { "item", "elbow.L" }, { "to", "spine" }, { "to_tip", true } });
    BOOST_CHECK_SMALL(glm::distance(ran.at("elbow.L"), glm::vec3(3.0F, 0.0F, 0.0F)), STILL);
    BOOST_CHECK_SMALL(glm::distance(ran.at("wrist.L") - ran.at("elbow.L"), across), STILL);
    BOOST_CHECK_SMALL(apart(ran.limb->points(), shown), STILL);

    // one that is there already is no change
    const std::size_t depth = ran.document->history()->undoDepth();
    BOOST_CHECK_EQUAL(ran.refused("joint::connect", { { "item", "elbow.L" }, { "to", "spine" }, { "to_tip", true } }), "");
    BOOST_CHECK_EQUAL(ran.document->history()->undoDepth(), depth);
    BOOST_CHECK_EQUAL(ran.refused("joint::connect", { { "item", "spine" }, { "to", "wrist.L" } }), "connect joint: spine cannot go beneath wrist.L");
    BOOST_CHECK_EQUAL(ran.refused("joint::connect", { { "item", "spine" }, { "to", "Sleeve" } }), "connect joint: Sleeve is not a joint");
}

/**
 * A joint moved with the mesh left as it is takes another rest. The sleeve and the joints beneath
 * stay, unless these are to go along. The joint then moves the sleeve from where it now is.
 **/
BOOST_FIXTURE_TEST_CASE(a_joint_moves_while_the_mesh_stays, Both) {
    const std::vector<glm::vec3> shown = ran.limb->points();
    const v3d::type::Transform own = ran.joint("elbow.L")->placement();
    const glm::vec3 elbow = ran.at("elbow.L");
    const glm::vec3 wrist = ran.at("wrist.L");
    step("joint::move", { { "items", { "elbow.L" } }, { "translation", { 0.5, 0.25, -1 } }, { "rotation", { 0, 0, 40 } } });
    BOOST_CHECK_SMALL(glm::distance(ran.at("elbow.L"), elbow + glm::vec3(0.5F, 0.25F, -1.0F)), STILL);
    BOOST_CHECK_SMALL(glm::distance(ran.at("wrist.L"), wrist), STILL);
    BOOST_CHECK(ran.joint("elbow.L")->placement().rotation == own.rotation);
    BOOST_CHECK_SMALL(apart(ran.limb->points(), shown), STILL);

    step("joint::move", { { "items", { "shoulder.L" } }, { "translation", { 0, 1, 0 } }, { "beneath", true } });
    BOOST_CHECK_SMALL(glm::distance(ran.at("wrist.L"), wrist + glm::vec3(0.0F, 1.0F, 0.0F)), STILL);
    BOOST_CHECK_SMALL(apart(ran.limb->points(), shown), STILL);

    // turned now, the elbow turns the sleeve about its new place
    const glm::vec3 place = ran.at("elbow.L");
    const float reach = glm::distance(shown.back(), place);
    ran.limb->elbow->rotation(own.rotation * v3d::editor::test::Limb::turn(90.0F));
    BOOST_CHECK(apart(ran.limb->points(), shown) > 0.5F);
    BOOST_CHECK_SMALL(glm::distance(ran.at("elbow.L"), place), STILL);
    BOOST_CHECK(reach > 0.0F);
    BOOST_CHECK_EQUAL(ran.refused("joint::move", { { "items", { "elbow.L" } } }), "move joint: give a translation or a rotation");
    BOOST_CHECK_EQUAL(ran.refused("joint::move", { { "items", { "Sleeve" } }, { "translation", { 1, 0, 0 } } }), "move joint: Sleeve is not a joint");
}

/**
 * Each joint is turned so that its axis runs at the joint beneath it, and its bone is as long as
 * the distance. The last runs the way the one above it does. No joint and no point of the sleeve
 * moves.
 **/
BOOST_FIXTURE_TEST_CASE(joints_are_turned_along_their_bones, Both) {
    for (const Desk* desk : { &ran, &scripted }) {
        desk->joint("elbow.L")->rest({ .position = glm::vec3(1.0F, 1.5F, -0.5F) });
    }
    const std::vector<glm::vec3> shown = ran.limb->points();
    const std::vector<glm::vec3> stood{ ran.at("shoulder.L"), ran.at("elbow.L"), ran.at("wrist.L") };
    const auto along = [this](const std::string& name) {
        const boost::shared_ptr<Joint> joint = ran.joint(name);
        return glm::normalize(glm::vec3(ran.world(name) * glm::vec4(v3d::editor::scene::item::along(joint->axis()), 0.0F)));
    };
    step("joint::orient", { { "items", { "shoulder.L", "elbow.L", "wrist.L" } }, { "axis", "-y" } });
    BOOST_CHECK(ran.joint("shoulder.L")->axis() == Joint::Axis::MinusY);
    BOOST_CHECK_SMALL(apart({ ran.at("shoulder.L"), ran.at("elbow.L"), ran.at("wrist.L") }, stood), STILL);
    BOOST_CHECK_SMALL(apart(ran.limb->points(), shown), STILL);
    for (const auto& [name, next] : { std::pair("shoulder.L", "elbow.L"), std::pair("elbow.L", "wrist.L") }) {
        const boost::shared_ptr<Joint> joint = ran.joint(name);
        BOOST_CHECK_SMALL(glm::distance(glm::vec3(ran.world(name) * glm::vec4(joint->tip(), 1.0F)), ran.at(next)), STILL);
    }
    BOOST_CHECK_SMALL(glm::distance(along("wrist.L"), along("elbow.L")), 1e-4F);
    BOOST_CHECK_EQUAL(ran.joint("wrist.L")->length(), 2.0F);
    BOOST_CHECK_EQUAL(ran.refused("joint::orient", { { "items", { "wrist.L" } }, { "axis", "w" } }), "orient joint: w is not an axis, which is x, y, z, -x, -y or -z");
}

/**
 * The image of a chain has the names of the other side and stands mirrored across x at its rest,
 * whatever pose the chain is in. The same turn of a joint and of its image poses them as images.
 **/
BOOST_FIXTURE_TEST_CASE(a_mirrored_chain_is_the_other_side, Both) {
    for (const Desk* desk : { &ran, &scripted }) {
        desk->joint("elbow.L")->rest({ .position = glm::vec3(2.0F, 0.5F, 0.25F), .rotation = v3d::editor::test::Limb::turn(15.0F) });
    }
    step("joint::mirror", { { "items", { "shoulder.L" } } });
    BOOST_CHECK_EQUAL(ran.above("shoulder.R"), "spine");
    BOOST_CHECK_EQUAL(ran.above("elbow.R"), "shoulder.R");
    BOOST_CHECK_EQUAL(ran.above("wrist.R"), "elbow.R");
    BOOST_CHECK(ran.document->scene()->selection() == v3d::editor::scene::Items{ ran.joint("shoulder.R") });
    // the image of the hand alone goes beneath the other elbow, and takes the next free name
    step("joint::mirror", { { "items", { "wrist.L" } }, { "across", "x" } });
    BOOST_CHECK_EQUAL(ran.above("wrist.R.001"), "elbow.R");
    BOOST_CHECK_EQUAL(ran.refused("joint::mirror", { { "items", { "wrist.L" } }, { "across", "q" } }), "mirror joint: q is not an axis, which is x, y or z");

    const glm::mat4 across(glm::vec4(-1.0F, 0.0F, 0.0F, 0.0F), glm::vec4(0.0F, 1.0F, 0.0F, 0.0F), glm::vec4(0.0F, 0.0F, 1.0F, 0.0F), glm::vec4(0.0F, 0.0F, 0.0F, 1.0F));
    const glm::mat4 back(glm::vec4(-1.0F, 0.0F, 0.0F, 0.0F), glm::vec4(0.0F, -1.0F, 0.0F, 0.0F), glm::vec4(0.0F, 0.0F, -1.0F, 0.0F), glm::vec4(0.0F, 0.0F, 0.0F, 1.0F));
    const auto image = [&](const std::string& name) {
        const glm::mat4 wanted = across * ran.world(name + ".L") * back;
        const glm::mat4 found = ran.world(name + ".R");
        float most = 0.0F;
        for (glm::length_t column = 0; column < 4; column++) {
            most = std::max(most, glm::distance(wanted[column], found[column]));
        }
        return most;
    };
    for (const std::string& name : std::vector<std::string>{ "shoulder", "elbow", "wrist" }) {
        ran.joint(name + ".L")->placement({});
        BOOST_CHECK(ran.joint(name + ".R")->placement().matrix() == glm::mat4(1.0F));
        BOOST_CHECK(ran.joint(name + ".R")->axis() == Joint::Axis::MinusX);
        BOOST_CHECK_EQUAL(ran.joint(name + ".R")->length(), 2.0F);
    }
    BOOST_CHECK_SMALL(image("shoulder") + image("elbow") + image("wrist"), STILL);
    for (const char* const side : { ".L", ".R" }) {
        ran.joint(std::string("shoulder") + side)->rotation(v3d::editor::test::Limb::turn(50.0F));
        ran.joint(std::string("elbow") + side)->rotation(v3d::editor::test::Limb::turn(-70.0F));
    }
    BOOST_CHECK_SMALL(image("shoulder") + image("elbow") + image("wrist"), STILL);
}

/**
 * The rest pose takes away every joint's own numbers, and the bind pose puts the joints where they
 * were when the sleeve was bound, though their rests have changed since.
 **/
BOOST_FIXTURE_TEST_CASE(joints_return_to_their_rest_and_their_bind, Both) {
    const auto modelled = [](const Desk& desk) {
        std::vector<glm::vec3> made;
        const auto& geometry = *desk.limb->sleeve->geometry();
        made.reserve(geometry.vertexCount());
        for (v3d::brep::Index point = 0; point < geometry.vertexCount(); point++) {
            made.push_back(geometry.vertex(point)->point());
        }
        return made;
    };
    // one joint alone: the elbow is straight and the shoulder stays turned
    step("joint::to_rest", { { "items", { "elbow.L" } } });
    BOOST_CHECK(ran.joint("elbow.L")->placement().matrix() == glm::mat4(1.0F));
    BOOST_CHECK(ran.joint("shoulder.L")->placement().matrix() != glm::mat4(1.0F));
    std::ignore = ran.document->undo();
    std::ignore = scripted.document->undo();

    // the pose becomes the rest, which leaves the bind where it was
    for (const Desk* desk : { &ran, &scripted }) {
        for (const boost::shared_ptr<Joint>& joint : { desk->limb->shoulder, desk->limb->elbow }) {
            joint->rest(v3d::editor::scene::item::posed(joint->rest(), joint->placement()));
            joint->placement({});
        }
    }
    BOOST_CHECK(apart(ran.limb->points(), modelled(ran)) > 0.5F);
    step("joint::to_bind", { { "items", { "wrist.L" } }, { "whole", true } });
    BOOST_CHECK_SMALL(apart(ran.limb->points(), modelled(ran)), 1e-4F);
    BOOST_CHECK_SMALL(glm::distance(ran.at("wrist.L"), glm::vec3(6.0F, 0.0F, 0.0F)), 1e-4F);
    BOOST_CHECK(ran.joint("shoulder.L")->placement().matrix() != glm::mat4(1.0F));
    step("joint::to_rest", { { "items", { "wrist.L" } }, { "whole", true } });
    BOOST_CHECK(apart(ran.limb->points(), modelled(ran)) > 0.5F);

    // a pose already there is no change, and a joint no skin follows has no bind pose
    const std::size_t depth = ran.document->history()->undoDepth();
    BOOST_CHECK_EQUAL(ran.refused("joint::to_rest", { { "items", { "wrist.L" } }, { "whole", true } }), "");
    BOOST_CHECK_EQUAL(ran.document->history()->undoDepth(), depth);
    BOOST_CHECK_EQUAL(ran.refused("joint::to_bind", { { "items", { "spine" } } }), "to bind pose: no skin follows spine");
    BOOST_CHECK_EQUAL(ran.refused("joint::to_bind", {}), "to bind pose: joints are selected or given, and none was");
}

/**
 * A return is keyed while auto key is on, and undo takes the key back with it.
 **/
BOOST_FIXTURE_TEST_CASE(a_return_is_keyed_with_auto_key, Desk) {
    v3d::editor::scene::Timeline timeline = document->scene()->timeline();
    timeline.autoKey = true;
    document->scene()->timeline(timeline);
    BOOST_CHECK_EQUAL(refused("joint::to_rest", { { "items", { "elbow.L" } } }), "");
    BOOST_CHECK(!document->scene()->curves(limb->elbow->id()).empty());
    std::ignore = document->undo();
    BOOST_CHECK(document->scene()->curves(limb->elbow->id()).empty());
    BOOST_CHECK(limb->elbow->placement().rotation == v3d::editor::test::Limb::turn(35.0F));
}

/**
 * From the menu the commands take what is selected: the lower of two joints to insert above, and
 * the second of two to go beneath the first.
 **/
BOOST_FIXTURE_TEST_CASE(the_selection_fills_what_is_not_given, Desk) {
    const auto select = [this](const std::vector<std::string>& names) {
        document->scene()->deselect();
        for (const std::string& name : names) {
            document->scene()->named(name)->selected(true);
        }
    };
    BOOST_CHECK_EQUAL(refused("joint::insert", {}), "insert joint: a joint is selected or given, and the new one goes between it and the one above it");
    BOOST_CHECK_EQUAL(refused("joint::connect", {}), "connect joint: two joints are selected or given");
    BOOST_CHECK_EQUAL(refused("joint::remove", {}), "remove joint: joints are selected or given, and none was");
    select({ "shoulder.L", "elbow.L" });
    BOOST_CHECK_EQUAL(refused("joint::insert", {}), "");
    BOOST_CHECK_EQUAL(above("elbow.L"), "Joint");
    select({ "spine", "wrist.L" });
    BOOST_CHECK_EQUAL(refused("joint::connect", {}), "");
    BOOST_CHECK_EQUAL(above("wrist.L"), "spine");
}

/**
 * A whole skeleton is selected from any of its joints, named or selected, and nothing else is.
 **/
BOOST_FIXTURE_TEST_CASE(a_skeleton_is_selected, Desk) {
    const auto selected = [this]() {
        std::string names;
        for (const auto& each : document->scene()->selection()) {
            names += each->name() + " ";
        }
        return names;
    };
    const std::size_t depth = document->history()->undoDepth();
    limb->sleeve->selected(true);
    BOOST_CHECK_EQUAL(refused("select::skeleton", {}), "select skeleton: a joint is selected or given");
    limb->elbow->selected(true);
    BOOST_CHECK_EQUAL(refused("select::skeleton", {}), "");
    BOOST_CHECK_EQUAL(selected(), "spine shoulder.L elbow.L wrist.L ");
    document->scene()->deselect();
    scripting.line("select.skeleton({ items: ['wrist.L'] });");
    BOOST_CHECK_EQUAL(selected(), "spine shoulder.L elbow.L wrist.L ");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

/**
 * The tool that draws joints and the choice to move joints alone are marked while they are on, and
 * a manipulator takes the place of the tool.
 **/
BOOST_FIXTURE_TEST_CASE(the_tools_are_marked_while_they_are_on, Desk) {
    const auto on = [this](const std::string& name) {
        for (const auto& [each, checked] : table.checked()) {
            if (each == name) {
                return checked;
            }
        }
        return false;
    };
    BOOST_CHECK(!on("joint::draw"));
    BOOST_CHECK_EQUAL(refused("joint::draw", {}), "");
    BOOST_CHECK(on("joint::draw") && tools.joints->on() && !tools.selecting());
    tools.paint();
    BOOST_CHECK(!on("joint::draw") && tools.brush->on());
    tools.drawJoints();
    BOOST_CHECK(on("joint::draw") && !tools.brush->on());
    tools.transformMode(v3d::editor::tool::Transform::Mode::Rotate);
    BOOST_CHECK(!on("joint::draw") && tools.selecting());
    BOOST_CHECK(!on("joint::move_alone"));
    tools.transform->alone(true);
    BOOST_CHECK(on("joint::move_alone"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
