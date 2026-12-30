/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/deform/DeformerCommands.h>
#include <vertical3d/src/app/deform/WrapCommands.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace deform = v3d::editor::scene::deform;
using v3d::editor::app::Ran;
using v3d::editor::scene::item::Mesh;

/**
 * The wrap command and the other deformer commands, in a table and bound into a runtime, over a
 * document holding a cube, a plane above it and a cone. Nothing is written to its project.
 **/
struct Desk {
    Desk() :
        table(&commands, []() {}),
        scripting(&table),
        deformers({ .reporter = reporter, .document = document }),
        wraps({ .reporter = reporter, .document = document }) {
        deformers.registerCommands(&table);
        wraps.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, boost::filesystem::temp_directory_path() / "v3d_wrap_commands");
        BOOST_REQUIRE(document->createPrimitive(v3d::editor::document::Document::Primitive::Cube).has_value());
        BOOST_REQUIRE(document->createPrimitive(v3d::editor::document::Document::Primitive::Plane).has_value());
        BOOST_REQUIRE(document->createPrimitive(v3d::editor::document::Document::Primitive::Cone).has_value());
        mesh("Plane")->translation(glm::vec3(0.0F, 0.75F, 0.0F));
        document->scene()->deselect();
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    boost::shared_ptr<Mesh> mesh(const std::string& name) const {
        const boost::shared_ptr<Mesh> found = v3d::editor::scene::item::as<Mesh>(document->scene()->named(name));
        if (!found) {
            throw std::runtime_error("the scene has no " + name);
        }
        return found;
    }

    deform::PerPoint held(const std::string& name) const {
        return deform::pointsOf(*mesh(name)->geometry());
    }

    deform::PerPoint shown(const std::string& name) const {
        return deform::pointsOf(*document->scene()->evaluate().shape(*mesh(name)).geometry);
    }

    void run(const std::string& name, const boost::json::object& given) {
        const Ran ran = table.run(name, given);
        BOOST_REQUIRE_MESSAGE(ran.has_value(), name << " " << (ran ? std::string() : ran.error().reason));
    }

    /** Why a command refused, or nothing when it did not. **/
    std::string refused(const std::string& name, const boost::json::object& given) {
        const Ran ran = table.run(name, given);
        return ran ? std::string() : ran.error().reason;
    }

    /** Move the cube along x, as an edit in the history. **/
    void slide(float x) const {
        BOOST_REQUIRE(document->set({ mesh("Cube") }, "translation.x", x).has_value());
    }

    /** Extrude one face of a mesh, and return what the document says. **/
    std::string extrude(const std::string& name) const {
        document->scene()->deselect();
        mesh(name)->selected(true);
        document->scene()->components().select(mesh(name)->id(), v3d::editor::scene::item::Component::Face, 0, true);
        const v3d::editor::document::Outcome done = document->extrudeFaces();
        document->scene()->deselect();
        return done ? done->message : done.error().reason;
    }

    /** The line the journal lists for the last command. **/
    std::string line() const {
        const std::size_t count = table.journal()->entries().size();
        return table.journal()->entries().at(count - 2).text;
    }

    /** Where each mesh is, and what each of its deformers is bound to and where that was. **/
    std::string look() const {
        std::ostringstream made;
        for (const boost::shared_ptr<v3d::editor::scene::item::Item>& each : document->scene()->items()) {
            made << each->name() << " " << each->placement().position.x;
            for (const deform::Deformer& deformer : mesh(each->name())->deformers().deformers()) {
                made << " " << deformer.name << " by " << deformer.item;
                if (deformer.binding) {
                    made << " at " << deformer.binding->rest.at(0).x << " " << deformer.binding->places.size();
                }
            }
            made << "\n";
        }
        return made.str();
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    v3d::editor::app::Reporter reporter;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::deform::DeformerCommands deformers;
    v3d::editor::app::deform::WrapCommands wraps;
};

/**
 * Binds of every form, in an order that each changes something. A step with no name slides the
 * cube.
 **/
std::vector<std::pair<std::string, boost::json::object>> everything() {
    return {
        { "wrap::bind", { { "item", "Plane" }, { "surface", "Cube" } } },
        { "", {} },
        { "wrap::bind", { { "item", "Plane" } } },
        { "deform::add", { { "item", "Plane" }, { "kind", "wrap" }, { "name", "Loose" } } },
        { "wrap::bind", { { "item", "Plane" }, { "deformer", "Loose" }, { "surface", "Cone" } } },
        { "wrap::bind", { { "item", "Plane" }, { "deformer", "Loose" }, { "surface", "Cube" } } } };
}

BOOST_AUTO_TEST_SUITE(wrap_commands_test)

/**
 * A bind makes the same scene and history from the command table and from a script. Each is one
 * change. Undo goes back through every state, and redo comes back.
 **/
BOOST_AUTO_TEST_CASE(a_script_and_the_table_make_the_same_wraps) {
    Desk ran;
    Desk scripted;
    std::vector<std::string> looks = { ran.look() };
    const std::size_t depth = ran.document->history()->undoDepth();
    for (const auto& [name, given] : everything()) {
        BOOST_TEST_CONTEXT(name) {
            if (name.empty()) {
                ran.slide(0.5F);
                scripted.slide(0.5F);
            } else {
                ran.run(name, given);
                scripted.scripting.line(ran.line());
            }
            BOOST_CHECK_EQUAL(ran.document->history()->undoDepth(), depth + looks.size());
            BOOST_CHECK_EQUAL(scripted.look(), ran.look());
            BOOST_CHECK(ran.look() != looks.back());
            looks.push_back(ran.look());
        }
    }
    for (std::size_t state = looks.size() - 1; state > 0; state--) {
        BOOST_REQUIRE(ran.document->history()->undo());
        BOOST_CHECK_EQUAL(ran.look(), looks[state - 1]);
    }
    for (std::size_t state = 1; state < looks.size(); state++) {
        BOOST_REQUIRE(ran.document->history()->redo());
        BOOST_CHECK_EQUAL(ran.look(), looks[state]);
    }
}

/**
 * The selected mesh is bound again to the surface it follows, where both show, and keeps its one
 * wrap. The points it is bound with are those from before the wrap, so it shows undeformed there.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_bound_again, Desk) {
    run("wrap::bind", { { "item", "Plane" }, { "surface", "Cube" } });
    BOOST_CHECK(shown("Plane") == held("Plane"));
    slide(0.5F);
    BOOST_CHECK(shown("Plane") != held("Plane"));
    mesh("Plane")->selected(true);
    run("wrap::bind", {});
    BOOST_CHECK_EQUAL(line(), "wrap.bind({ item: \"Plane\" })");
    BOOST_CHECK(shown("Plane") == held("Plane"));
    BOOST_CHECK_EQUAL(mesh("Plane")->deformers().deformers().size(), 1U);

    // the same bind again changes nothing
    const std::size_t depth = document->history()->undoDepth();
    run("wrap::bind", { { "surface", "Cube" } });
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

/**
 * A command that cannot be done is refused, and changes nothing. Two meshes cannot wrap each other.
 **/
BOOST_FIXTURE_TEST_CASE(what_cannot_be_bound_is_refused, Desk) {
    run("wrap::bind", { { "item", "Plane" }, { "surface", "Cube" } });
    run("deform::add", { { "item", "Cone" }, { "kind", "wrap" }, { "name", "Loose" } });
    run("deform::add", { { "item", "Cone" }, { "kind", "skin" }, { "name", "Skin" } });
    const std::string before = look();
    const std::size_t depth = document->history()->undoDepth();
    const std::string mutual = refused("wrap::bind", { { "item", "Cube" }, { "surface", "Plane" } });
    BOOST_CHECK_MESSAGE(mutual.starts_with("bind wrap: the shape of Cube would be made from itself, through Plane"), mutual);
    BOOST_CHECK_EQUAL(refused("wrap::bind", { { "item", "Cube" }, { "surface", "Cube" } }), "bind wrap: Cube cannot follow itself");
    BOOST_CHECK_EQUAL(refused("wrap::bind", { { "item", "Cube" }, { "surface", "Gone" } }), "bind wrap: there is no mesh called Gone");
    BOOST_CHECK_EQUAL(refused("wrap::bind", { { "item", "Cube" } }),
        "bind wrap: Cube has no wrap to bind again, so name the mesh it is to follow as the surface");
    BOOST_CHECK_EQUAL(refused("wrap::bind", { { "item", "Cone" } }), "bind wrap: name the mesh that Cone is to follow, as the surface");
    BOOST_CHECK_EQUAL(refused("wrap::bind", { { "item", "Cone" }, { "deformer", "Skin" }, { "surface", "Cube" } }), "bind wrap: Skin is not a wrap");
    BOOST_CHECK_EQUAL(refused("wrap::bind", { { "item", "Cone" }, { "deformer", "Gone" }, { "surface", "Cube" } }),
        "bind wrap: Cone has no deformer called Gone");
    mesh("Cube")->scale(glm::vec3(1.0F, 0.0F, 1.0F));
    BOOST_CHECK_EQUAL(refused("wrap::bind", { { "item", "Cone" }, { "surface", "Cube" } }),
        "bind wrap: Cone cannot be bound where it or Cube is scaled to nothing");
    BOOST_CHECK_EQUAL(look(), before);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);

    run("wrap::bind", { { "item", "Cone" }, { "surface", "Plane" } });
    BOOST_CHECK_EQUAL(refused("wrap::bind", { { "item", "Cone" } }), "bind wrap: Cone has 2 wraps, so name one of them as the deformer");
}

/**
 * An edit that gives either mesh other vertices or faces names the wrap that does not fit, and the
 * mesh shows undeformed. A bind makes it follow again, and so does undo.
 **/
BOOST_AUTO_TEST_CASE(an_edit_that_unbinds_is_reported) {
    for (const char* const edited : { "Cube", "Plane" }) {
        BOOST_TEST_CONTEXT(edited) {
            Desk desk;
            desk.run("wrap::bind", { { "item", "Plane" }, { "surface", "Cube" } });
            desk.slide(0.5F);
            const deform::PerPoint followed = desk.shown("Plane");
            const std::string said = desk.extrude(edited);
            BOOST_CHECK_MESSAGE(said.ends_with(". Wraps that do not fit until they are bound again: Wrap of Plane"), said);
            BOOST_CHECK(desk.shown("Plane") == desk.held("Plane"));
            BOOST_REQUIRE(desk.document->undo().has_value());
            BOOST_CHECK(desk.shown("Plane") == followed);
            BOOST_REQUIRE(desk.document->redo().has_value());
            desk.run("wrap::bind", { { "item", "Plane" } });
            desk.slide(1.0F);
            BOOST_CHECK(desk.shown("Plane") != desk.held("Plane"));
            // the cone is not part of any wrap
            BOOST_CHECK(desk.extrude("Cone").find("Wraps") == std::string::npos);
        }
    }
}

/**
 * Deleting the surface frees the mesh, and undo binds it again. A mesh copied with its surface
 * follows the copy, and one copied alone the surface it had.
 **/
BOOST_FIXTURE_TEST_CASE(a_surface_is_deleted_and_copied, Desk) {
    run("wrap::bind", { { "item", "Plane" }, { "surface", "Cube" } });
    slide(0.5F);
    const deform::PerPoint followed = shown("Plane");
    const v3d::editor::document::Outcome removed = document->remove({ mesh("Cube") });
    BOOST_REQUIRE(removed.has_value());
    BOOST_CHECK_MESSAGE(removed->message.ends_with("Deformers no longer bend by an item that was removed: Wrap of Plane"), removed->message);
    BOOST_CHECK(shown("Plane") == held("Plane"));
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK(shown("Plane") == followed);

    BOOST_REQUIRE(document->duplicate({ mesh("Plane") }).has_value());
    BOOST_CHECK_EQUAL(mesh("Plane.001")->deformers().deformers().at(0).item, mesh("Cube")->documentId());
    BOOST_REQUIRE(document->duplicate({ mesh("Plane"), mesh("Cube") }).has_value());
    BOOST_CHECK_EQUAL(mesh("Plane.002")->deformers().deformers().at(0).item, mesh("Cube.001")->documentId());
    BOOST_CHECK(shown("Plane.002") == followed);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
