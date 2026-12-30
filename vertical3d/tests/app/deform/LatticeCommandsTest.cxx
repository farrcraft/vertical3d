/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Index.h>
#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/deform/DeformerCommands.h>
#include <vertical3d/src/app/deform/LatticeCommands.h>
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
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <set>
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
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace deform = v3d::editor::scene::deform;
using v3d::editor::app::Ran;
using v3d::editor::scene::item::lattice::Cage;
using v3d::editor::scene::item::lattice::Counts;
using v3d::editor::scene::item::lattice::Interpolation;
using v3d::editor::scene::item::lattice::Lattice;
using v3d::editor::scene::item::Mesh;

/**
 * The lattice commands and the other deformer commands, in a table and bound into a runtime, over a
 * document holding a cube, a plane beside it and a group. Nothing is written to its project.
 **/
struct Desk {
    Desk() :
        table(&commands, []() {}),
        scripting(&table),
        deformers({ .reporter = reporter, .document = document }),
        lattices({ .reporter = reporter, .document = document }) {
        deformers.registerCommands(&table);
        lattices.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, boost::filesystem::temp_directory_path() / "v3d_lattice_commands");
        BOOST_REQUIRE(document->createPrimitive(v3d::editor::document::Document::Primitive::Cube).has_value());
        BOOST_REQUIRE(document->createPrimitive(v3d::editor::document::Document::Primitive::Plane).has_value());
        mesh("Plane")->translation(glm::vec3(3.0F, 0.0F, 0.0F));
        document->scene()->deselect();
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    template <typename Kind>
    boost::shared_ptr<Kind> item(const std::string& name) const {
        const boost::shared_ptr<Kind> found = v3d::editor::scene::item::as<Kind>(document->scene()->named(name));
        if (!found) {
            throw std::runtime_error("the scene has no " + name);
        }
        return found;
    }

    boost::shared_ptr<Mesh> mesh(const std::string& name) const {
        return item<Mesh>(name);
    }

    boost::shared_ptr<Lattice> lattice(const std::string& name) const {
        return item<Lattice>(name);
    }

    deform::PerPoint shown(const std::string& name) const {
        return deform::pointsOf(*document->scene()->evaluate().shape(*mesh(name)).geometry);
    }

    /** Move one point of a lattice, as an edit in the history. **/
    void pull(const std::string& name, v3d::brep::Index point, const glm::vec3& offset) const {
        document->scene()->deselect();
        lattice(name)->selected(true);
        document->scene()->components().select(lattice(name)->id(), v3d::editor::scene::item::Component::Vertex, point, true);
        BOOST_REQUIRE(document->moveParts(v3d::editor::scene::item::Component::Vertex, offset).has_value());
        document->scene()->deselect();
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

    /** The line the journal lists for the last command. **/
    std::string line() const {
        const std::size_t count = table.journal()->entries().size();
        return table.journal()->entries().at(count - 2).text;
    }

    /** Every item with its placement, the points of each lattice, and what each mesh bends by. **/
    std::string look() const {
        std::ostringstream made;
        for (const boost::shared_ptr<v3d::editor::scene::item::Item>& each : document->scene()->items()) {
            const glm::vec3 at = each->placement().position;
            const glm::vec3 size = each->placement().scale;
            made << each->name() << " " << at.x << " " << at.y << " " << at.z << " " << size.x << " " << size.y << " " << size.z;
            if (const boost::shared_ptr<Lattice> found = v3d::editor::scene::item::as<Lattice>(each)) {
                const Cage& cage = found->cage();
                made << " " << cage.counts()[0] << cage.counts()[1] << cage.counts()[2] << v3d::editor::scene::item::lattice::name(cage.interpolation());
                for (std::size_t point = 0; point < cage.size(); point++) {
                    made << " " << cage.offset(point).x;
                }
            } else if (const boost::shared_ptr<Mesh> bent = v3d::editor::scene::item::as<Mesh>(each)) {
                for (const deform::Deformer& deformer : bent->deformers().deformers()) {
                    made << " " << deformer.name << " by " << deformer.item;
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
    v3d::editor::app::deform::LatticeCommands lattices;
};

/**
 * A command and what it is given, or, with no name, a pull on a point of the first lattice.
 **/
using Step = std::pair<std::string, boost::json::object>;

/**
 * Every lattice command, each at least once, in an order that each of them changes something.
 **/
std::vector<Step> everything() {
    using boost::json::array;
    return {
        { "lattice::fit", { { "items", array{ "Cube" } }, { "counts", array{ 2, 2, 2 } }, { "interpolation", "trilinear" } } },
        { "", {} },
        { "create::lattice", { { "counts", array{ 2, 3, 4 } } } },
        { "lattice::use", { { "item", "Cube" }, { "deformer", "Lattice" }, { "lattice", "Lattice.001" } } },
        { "lattice::use", { { "item", "Plane" }, { "lattice", "Lattice" } } },
        { "deform::add", { { "item", "Plane" }, { "kind", "lattice" }, { "name", "Loose" } } },
        { "lattice::use", { { "item", "Plane" }, { "deformer", "Loose" }, { "lattice", "Lattice.001" } } },
        { "lattice::resize", { { "item", "Lattice" }, { "counts", array{ 3, 2, 4 } } } },
        { "lattice::interpolate", { { "item", "Lattice" }, { "interpolation", "bspline" } } } };
}

/** How far apart the points of two shapes are, at most. **/
float apart(const deform::PerPoint& first, const deform::PerPoint& second) {
    BOOST_REQUIRE_EQUAL(first.size(), second.size());
    float most = 0.0F;
    for (std::size_t each = 0; each < first.size(); each++) {
        most = glm::max(most, glm::length(first[each] - second[each]));
    }
    return most;
}

BOOST_AUTO_TEST_SUITE(lattice_commands_test)

/**
 * Every lattice command makes the same scene and history from the command table and from a script.
 * Each is one change. Undo goes back through every state, and redo comes back.
 **/
BOOST_AUTO_TEST_CASE(a_script_and_the_table_make_the_same_lattices) {
    Desk ran;
    Desk scripted;
    std::set<std::string> left;
    for (const auto& [name, parameters] : ran.table.scripted()) {
        if (name.find("lattice") != std::string::npos) {
            left.insert(name);
        }
    }
    BOOST_CHECK_EQUAL(left.size(), 5U);
    std::vector<std::string> looks = { ran.look() };
    const std::size_t depth = ran.document->history()->undoDepth();
    for (const auto& [name, given] : everything()) {
        BOOST_TEST_CONTEXT(name) {
            left.erase(name);
            if (name.empty()) {
                ran.pull("Lattice", 7, glm::vec3(0.5F, 0.0F, 0.0F));
                scripted.pull("Lattice", 7, glm::vec3(0.5F, 0.0F, 0.0F));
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
    BOOST_TEST(left.empty());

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
 * A lattice fitted to one mesh has the mesh's axes, stands round its points, goes beneath its
 * parent, and holds it at rest. One corner moved bends it.
 **/
BOOST_FIXTURE_TEST_CASE(a_lattice_fits_one_mesh, Desk) {
    const boost::shared_ptr<Mesh> cube = mesh("Cube");
    cube->placement({ .position = { 1.0F, 2.0F, 3.0F }, .rotation = glm::normalize(glm::quat(0.7F, 0.1F, 0.5F, 0.3F)), .scale = { 2.0F, 1.0F, 0.5F } });
    cube->selected(true);
    BOOST_REQUIRE(document->group({ cube }).has_value());
    document->scene()->deselect();
    const deform::PerPoint held = deform::pointsOf(*cube->geometry());
    cube->selected(true);
    run("lattice::fit", {});
    BOOST_CHECK_EQUAL(line(), "lattice.fit({ items: [\"Cube\"] })");

    const boost::shared_ptr<Lattice> made = lattice("Lattice");
    BOOST_CHECK(made->selected());
    BOOST_CHECK(!cube->selected());
    BOOST_CHECK(made->cage() == Cage());
    BOOST_CHECK(document->scene()->parent(made->id()) == document->scene()->parent(cube->id()));
    const glm::mat4 world = document->scene()->evaluate().placed(made->id()).world;
    const glm::mat4 meshWorld = document->scene()->evaluate().placed(cube->id()).world;
    // the cube is of size 1 round its own middle, so its box is the lattice's
    BOOST_CHECK_SMALL(glm::length(glm::vec3((world * glm::vec4(0.5F, 0.5F, 0.5F, 1.0F)) - (meshWorld * glm::vec4(0.5F, 0.5F, 0.5F, 1.0F)))), 1e-5F);
    BOOST_CHECK(shown("Cube") == held);
    pull("Lattice", 0, glm::vec3(0.5F));
    BOOST_CHECK_GT(apart(shown("Cube"), held), 0.01F);
}

/**
 * A lattice fitted to several meshes stands round them all along the world's axes, and each bends
 * by it. A mesh with no size along an axis gives the box a tenth of its greatest.
 **/
BOOST_FIXTURE_TEST_CASE(a_lattice_fits_several_meshes, Desk) {
    run("lattice::fit", { { "items", boost::json::array{ "Cube", "Plane" } } });
    const boost::shared_ptr<Lattice> both = lattice("Lattice");
    BOOST_CHECK(!document->scene()->parent(both->id()));
    BOOST_CHECK_CLOSE(both->placement().position.x, 1.5F, 0.01F);
    BOOST_CHECK_CLOSE(both->placement().scale.x, 4.0F, 0.01F);
    BOOST_CHECK_CLOSE(both->placement().scale.y, 1.0F, 0.01F);
    const deform::PerPoint cube = shown("Cube");
    const deform::PerPoint plane = shown("Plane");
    for (v3d::brep::Index point = 0; point < 27; point++) {
        pull("Lattice", point, glm::vec3(0.0F, 0.0F, 0.25F));
    }
    BOOST_CHECK_GT(apart(shown("Cube"), cube), 0.1F);
    BOOST_CHECK_GT(apart(shown("Plane"), plane), 0.1F);

    run("lattice::fit", { { "items", boost::json::array{ "Plane" } } });
    const glm::vec3 size = lattice("Lattice.001")->placement().scale;
    BOOST_CHECK_CLOSE(glm::min(size.x, glm::min(size.y, size.z)), glm::max(size.x, glm::max(size.y, size.z)) * 0.1F, 0.01F);
}

/**
 * Deleting the lattice a deformer names leaves the deformer with none, says which, and bends the
 * mesh no more. One undo brings both back.
 **/
BOOST_FIXTURE_TEST_CASE(deleting_the_lattice_frees_what_bent_by_it, Desk) {
    run("lattice::fit", { { "items", boost::json::array{ "Cube" } } });
    pull("Lattice", 0, glm::vec3(0.5F));
    const deform::PerPoint held = deform::pointsOf(*mesh("Cube")->geometry());
    const deform::PerPoint bent = shown("Cube");
    const std::string before = look();
    BOOST_REQUIRE(bent != held);

    const v3d::editor::document::Outcome removed = document->remove({ lattice("Lattice") });
    BOOST_REQUIRE(removed.has_value());
    BOOST_CHECK(removed->message.ends_with("Deformers no longer bend by an item that was removed: Lattice of Cube"));
    BOOST_CHECK_EQUAL(mesh("Cube")->deformers().deformers().at(0).item, 0);
    BOOST_CHECK(shown("Cube") == held);
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK_EQUAL(look(), before);
    BOOST_CHECK(shown("Cube") == bent);
    BOOST_REQUIRE(document->redo().has_value());
    BOOST_CHECK(shown("Cube") == held);
    BOOST_REQUIRE(document->undo().has_value());

    // a mesh that goes with its lattice comes back bent
    BOOST_REQUIRE(document->remove({ mesh("Cube"), lattice("Lattice") }).has_value());
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK(shown("Cube") == bent);
}

/**
 * A mesh copied with its lattice bends by the copy, and one copied alone by the lattice it had. The
 * copy of a lattice holds its points.
 **/
BOOST_FIXTURE_TEST_CASE(a_copy_bends_by_what_was_copied_with_it, Desk) {
    run("lattice::fit", { { "items", boost::json::array{ "Cube" } } });
    pull("Lattice", 0, glm::vec3(0.5F));
    BOOST_REQUIRE(document->duplicate({ mesh("Cube") }).has_value());
    BOOST_CHECK_EQUAL(mesh("Cube.001")->deformers().deformers().at(0).item, lattice("Lattice")->documentId());
    BOOST_REQUIRE(document->duplicate({ mesh("Cube"), lattice("Lattice") }).has_value());
    BOOST_CHECK_EQUAL(mesh("Cube.002")->deformers().deformers().at(0).item, lattice("Lattice.001")->documentId());
    BOOST_CHECK(lattice("Lattice.001")->cage() == lattice("Lattice")->cage());
}

/**
 * Other counts take up the shape and deselect the points, whose numbers change, and undo does the
 * same. Left out, they are one more along each axis, up to the most.
 **/
BOOST_FIXTURE_TEST_CASE(other_counts_deselect_the_points, Desk) {
    run("create::lattice", { { "counts", boost::json::array{ 2, 2, 15 } }, { "interpolation", "trilinear" } });
    const boost::shared_ptr<Lattice> made = lattice("Lattice");
    BOOST_CHECK(made->selected());
    const auto chosen = [&]() { return document->scene()->components().of(made->id(), v3d::editor::scene::item::Component::Vertex).size(); };
    const auto choose = [&]() { document->scene()->components().select(made->id(), v3d::editor::scene::item::Component::Vertex, 7, true); };
    choose();
    run("lattice::resize", {});
    BOOST_CHECK((made->cage().counts() == Counts{ 3, 3, 16 }));
    BOOST_CHECK_EQUAL(chosen(), 0U);
    choose();
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK_EQUAL(chosen(), 0U);
    run("lattice::resize", {});
    run("lattice::resize", {});
    BOOST_CHECK((made->cage().counts() == Counts{ 4, 4, 16 }));
    choose();
    run("lattice::interpolate", { { "interpolation", "bspline" } });
    BOOST_CHECK(made->cage().interpolation() == Interpolation::BSpline);
    BOOST_CHECK_EQUAL(chosen(), 1U);
}

/**
 * Setting a point's number keys it while auto key is on, and Set Key keys every number of the
 * lattice. Its counts then stay as they are until the keys go.
 **/
BOOST_FIXTURE_TEST_CASE(points_are_set_and_keyed, Desk) {
    run("create::lattice", { { "counts", boost::json::array{ 2, 2, 2 } } });
    const boost::shared_ptr<Lattice> made = lattice("Lattice");
    BOOST_REQUIRE(document->set({ made }, "point.3.y", 0.5F).has_value());
    BOOST_CHECK(made->cage().offset(3) == glm::vec3(0.0F, 0.5F, 0.0F));
    BOOST_CHECK(!document->set({ made }, "point.8.y", 0.5F).has_value());
    BOOST_CHECK(document->scene()->curves(made->id()).empty());
    document->scene()->timeline({ .frame = 5, .autoKey = true });
    BOOST_REQUIRE(document->set({ made }, "point.3.y", 0.75F).has_value());
    BOOST_CHECK_EQUAL(document->scene()->curves(made->id()).size(), 1U);
    BOOST_CHECK_EQUAL(refused("lattice::resize", {}), "resize lattice: the points of Lattice have keys, which other counts would give to other points");
    BOOST_REQUIRE(document->undo().has_value());
    run("lattice::resize", {});
    BOOST_REQUIRE(document->undo().has_value());

    BOOST_REQUIRE(document->key({ made }, 5).has_value());
    BOOST_CHECK_EQUAL(document->scene()->curves(made->id()).size(), 9U + 24U);
}

/**
 * A command that cannot be done is refused, and changes nothing. One with nothing to change says
 * so.
 **/
BOOST_FIXTURE_TEST_CASE(what_cannot_be_done_is_refused, Desk) {
    using boost::json::array;
    run("create::lattice", {});
    run("lattice::use", { { "item", "Cube" } });
    run("deform::add", { { "item", "Cube" }, { "kind", "skin" }, { "name", "Skin" } });
    const std::string look = this->look();
    const std::size_t depth = document->history()->undoDepth();
    BOOST_CHECK_EQUAL(refused("lattice::fit", { { "items", array{ "Lattice" } } }), "fit lattice: Lattice is not a mesh");
    BOOST_CHECK_EQUAL(refused("lattice::fit", { { "items", array{ "Cube" } }, { "counts", array{ 1, 2, 2 } } }), "fit lattice: a count is from 2 to 16");
    BOOST_CHECK_EQUAL(refused("create::lattice", { { "counts", array{ 2, 2 } } }),
        "create lattice: the counts are three whole numbers, how many points there are along x, y and z");
    BOOST_CHECK_EQUAL(refused("create::lattice", { { "interpolation", "cubic" } }), "create lattice: cubic is not trilinear or bspline");
    BOOST_CHECK_EQUAL(refused("lattice::use", { { "item", "Cube" }, { "lattice", "Plane" } }), "use lattice: there is no lattice called Plane");
    BOOST_CHECK_EQUAL(refused("lattice::use", { { "item", "Cube" }, { "deformer", "Skin" } }), "use lattice: Skin does not bend by a lattice");
    BOOST_CHECK_EQUAL(refused("lattice::use", { { "item", "Cube" }, { "deformer", "Gone" } }), "use lattice: Cube has no deformer called Gone");
    BOOST_CHECK_EQUAL(refused("lattice::interpolate", {}), "interpolate lattice: an interpolation is given, trilinear or bspline");
    run("lattice::use", { { "item", "Cube" } });
    run("lattice::use", { { "item", "Cube" }, { "deformer", "Lattice" } });
    run("lattice::resize", { { "counts", array{ 3, 3, 3 } } });
    run("lattice::interpolate", { { "interpolation", "bspline" } });
    BOOST_CHECK_EQUAL(this->look(), look);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
    document->scene()->deselect();
    BOOST_CHECK_EQUAL(refused("lattice::resize", {}), "resize lattice: one lattice is given or selected");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
