/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <api/ui/tests/support/Typeset.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/control/PropertiesEditor.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/deform/wrap/Fitting.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/tests/support/Deformers.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace deform = v3d::editor::scene::deform;
using v3d::editor::command::Deform;
using v3d::editor::scene::item::lattice::Cage;
using v3d::editor::scene::item::lattice::Lattice;
using v3d::editor::scene::item::Mesh;
using Written = v3d::ui::typeset::Written;

/**
 * The meshes Cube, Twin and Plane, of which Twin is a cube with its first point moved. The cube is
 * selected, and a properties editor of it is drawn into a region of 400 by 1500, ten pixels a
 * character.
 **/
struct Bench {
    /**
     * A name in a list, the label of the list, and a text drawn before it.
     **/
    struct Listed {
        std::string list;
        std::string name;
        std::string after{};
    };

    Bench() :
        document(boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(),
            boost::filesystem::temp_directory_path() / "v3d_deformer_properties")),
        layer(v3d::ui::typeset::mono(&written)),
        editor(document, [this](const v3d::editor::document::Outcome& outcome) { said.push_back(outcome ? outcome->message : outcome.error().reason); }) {
        using Primitive = v3d::editor::document::Document::Primitive;
        v3d::editor::test::deformable(document->scene().get());
        for (const Primitive each : { Primitive::Cube, Primitive::Cube, Primitive::Plane }) {
            BOOST_REQUIRE(document->createPrimitive(each).has_value());
        }
        document->scene()->items()[1]->name("Twin");
        mesh("Twin")->geometry()->vertex(0)->point(mesh("Twin")->geometry()->vertex(0)->point() + glm::vec3(0.0F, 0.0F, 1.0F));
        mesh("Twin")->geometry()->touch();
        canvas.resize(glm::uvec2(800, 1600));
        editor.icons([](const std::string& /*source*/) { return v3d::ui::Image(v3d::render::realtime::resource::TextureHandle(9)); });
        select("Cube");
    }

    boost::shared_ptr<Mesh> mesh(const std::string& name) const {
        const boost::shared_ptr<Mesh> found = v3d::editor::scene::item::as<Mesh>(document->scene()->named(name));
        if (!found) {
            throw std::runtime_error("the scene has no mesh " + name);
        }
        return found;
    }

    boost::shared_ptr<Lattice> lattice() const {
        const boost::shared_ptr<Lattice> found = v3d::editor::scene::item::as<Lattice>(document->scene()->named("Lattice"));
        if (!found) {
            throw std::runtime_error("the scene has no lattice");
        }
        return found;
    }

    /** One of the cube's deformers. **/
    const deform::Deformer& bent(const std::string& name) const {
        const deform::Deformer* const found = mesh("Cube")->deformers().named(name);
        if (found == nullptr) {
            throw std::runtime_error("the cube has no " + name);
        }
        return *found;
    }

    void select(const std::string& name) {
        document->scene()->deselect();
        document->scene()->named(name)->selected(true);
        frame({});
        frame({});
    }

    void add(const std::string& kind) {
        BOOST_REQUIRE(document->deform(Deform::add(document->scene(), mesh("Cube"), kind, "")).has_value());
        frame({});
    }

    /** The names of the cube's deformers in the order they run, each off one after a minus. **/
    std::vector<std::string> order() const {
        std::vector<std::string> names;
        for (const deform::Deformer& each : mesh("Cube")->deformers().deformers()) {
            names.push_back((each.on ? "" : "-") + each.name);
        }
        return names;
    }

    void frame(const v3d::ui::Immediate::Input& input) {
        written.clear();
        canvas.clear();
        layer.begin(&canvas, input);
        editor.draw(&layer, 1, glm::vec4(0.0F, 0.0F, 400.0F, 1500.0F));
        layer.end();
    }

    bool wrote(const std::string& text) const {
        return std::ranges::find(written, text, &Written::text) != written.end();
    }

    /**
     * A point in the widget whose label starts with a text, the first after another text was drawn.
     **/
    glm::vec2 at(const std::string& label, const std::string& after = "Deformers") const {
        auto from = std::ranges::find(written, after, &Written::text);
        BOOST_REQUIRE_MESSAGE(from != written.end(), after);
        from = std::find_if(from, written.end(), [&label](const Written& each) { return each.text.starts_with(label); });
        BOOST_REQUIRE_MESSAGE(from != written.end(), label);
        return from->pen + glm::vec2(5.0F, -4.0F);
    }

    /**
     * A point on the eye at the end of a deformer's row.
     **/
    glm::vec2 eye(const std::string& label) {
        const glm::vec2 row = at(label);
        float right = 0.0F;
        for (const auto& vertex : canvas.vertices()) {
            if (vertex.colour == layer.dressing().secondaryText && std::abs(vertex.position.y - row.y) < 12.0F) {
                right = std::max(right, vertex.position.x);
            }
        }
        BOOST_REQUIRE_GT(right, 0.0F);
        return { right - 2.0F, row.y };
    }

    /**
     * Press at a point, move in steps, and let go, a frame for each.
     **/
    void drag(const glm::vec2& from, const std::vector<float>& steps) {
        v3d::ui::Immediate::Input input;
        input.cursor = from;
        frame(input);
        input.down = true;
        input.pressed = true;
        frame(input);
        input.pressed = false;
        for (const float step : steps) {
            input.cursor.x = from.x + step;
            frame(input);
        }
        input.down = false;
        input.released = true;
        frame(input);
        frame({});
    }

    void click(const glm::vec2& point) {
        drag(point, {});
    }

    /**
     * Choose an item of a list, which is drawn over everything else.
     **/
    void pick(const Listed& listed) {
        click(at(listed.list, listed.after.empty() ? "Deformers" : listed.after));
        const auto found = std::find_if(written.rbegin(), written.rend(), [&listed](const Written& each) { return each.text == listed.name; });
        BOOST_REQUIRE_MESSAGE(found != written.rend(), listed.name);
        click(found->pen + glm::vec2(5.0F, -4.0F));
        frame({});
    }

    /** Every deformer of every mesh with what it refers to, and every lattice, in words. **/
    std::string look() const {
        std::ostringstream made;
        for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : document->scene()->items()) {
            made << item->name();
            if (const boost::shared_ptr<Mesh> each = v3d::editor::scene::item::as<Mesh>(item)) {
                made << " of " << deform::targetsOf(each->geometry()->attributes()).size();
                for (const deform::Deformer& deformer : each->deformers().deformers()) {
                    made << " " << deformer.id << " " << deformer.name << (deformer.on ? " on" : " off") << " by " << deformer.item << deformer.target
                         << (deformer.binding ? " bound" : "");
                    for (const auto& [name, number] : deformer.numbers) {
                        made << " " << name << " " << number;
                    }
                }
            } else if (const boost::shared_ptr<Lattice> box = v3d::editor::scene::item::as<Lattice>(item)) {
                const Cage& cage = box->cage();
                made << " " << cage.counts()[0] << cage.counts()[1] << cage.counts()[2] << v3d::editor::scene::item::lattice::name(cage.interpolation());
                for (std::size_t point = 0; point < cage.size(); point++) {
                    made << " " << cage.offset(point).x << " " << cage.offset(point).y << " " << cage.offset(point).z;
                }
            }
            made << "\n";
        }
        return made.str();
    }

    /**
     * Do something to the editor, and check that it is one change of a name that undo takes back.
     **/
    void one(const std::string& name, const std::function<void()>& act) {
        BOOST_TEST_CONTEXT(name) {
            const std::size_t depth = document->history()->undoDepth();
            const std::string before = look();
            act();
            const std::string after = look();
            BOOST_CHECK_NE(after, before);
            BOOST_REQUIRE_EQUAL(document->history()->undoDepth(), depth + 1);
            BOOST_CHECK_EQUAL(document->history()->undo()->name(), name);
            BOOST_CHECK_EQUAL(look(), before);
            document->history()->redo();
            BOOST_CHECK_EQUAL(look(), after);
            frame({});
        }
    }

    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::render::realtime::canvas::Canvas canvas;
    std::vector<Written> written;
    std::vector<std::string> said;  /**< what each change reported **/
    v3d::ui::Immediate layer;
    v3d::editor::control::PropertiesEditor editor;
};

using Names = std::vector<std::string>;

BOOST_AUTO_TEST_SUITE(deformer_properties_test)

/**
 * A mesh lists its deformers in the order they run. Each can be moved, switched off and on, and
 * taken out, as one change.
 **/
BOOST_FIXTURE_TEST_CASE(a_stack_is_changed, Bench) {
    add("offset");
    add("turn");
    BOOST_CHECK_LT(at("Offset").y, at("Turn").y);
    one("reorder deformer", [this]() { click(at("Move Down", "Offset")); });
    BOOST_TEST((order() == Names{ "Turn", "Offset" }), boost::test_tools::per_element());
    BOOST_CHECK_LT(at("Turn").y, at("Offset").y);
    one("reorder deformer", [this]() { click(at("Move Up", "Offset")); });
    BOOST_TEST((order() == Names{ "Offset", "Turn" }), boost::test_tools::per_element());

    // the first cannot go further up, nor the last further down
    const std::size_t depth = document->history()->undoDepth();
    click(at("Move Up", "Offset"));
    click(at("Move Down", "Turn"));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);

    one("disable deformer", [this]() { click(eye("Offset")); });
    BOOST_TEST((order() == Names{ "-Offset", "Turn" }), boost::test_tools::per_element());
    one("enable deformer", [this]() { click(eye("Offset")); });
    one("remove deformer", [this]() { click(at("Remove", "Offset")); });
    BOOST_TEST((order() == Names{ "Turn" }), boost::test_tools::per_element());
    BOOST_CHECK(!wrote("Offset"));
}

/**
 * A click on a deformer's row hides what is under it, and another shows it.
 **/
BOOST_FIXTURE_TEST_CASE(a_row_folds, Bench) {
    add("turn");
    BOOST_CHECK(wrote("Angle"));
    click(at("Turn"));
    BOOST_CHECK(!wrote("Angle"));
    BOOST_CHECK(wrote("Turn"));
    click(at("Turn"));
    BOOST_CHECK(wrote("Angle"));
}

/**
 * A name is typed beside another deformer's name field, and is one change when the typing ends.
 **/
BOOST_FIXTURE_TEST_CASE(a_deformer_is_named, Bench) {
    add("offset");
    add("turn");
    one("rename deformer", [this]() {
        click(at("Name", "Offset"));
        BOOST_REQUIRE(layer.typing());
        layer.press("end");
        BOOST_CHECK(layer.typed("s"));
        frame({});
        BOOST_CHECK_EQUAL(bent("Offset").name, "Offset");
        layer.press("return");
        frame({});
        frame({});
    });
    BOOST_TEST((order() == Names{ "Offsets", "Turn" }), boost::test_tools::per_element());
}

/**
 * A number is dragged as one change. While auto key is on the change keys it, and the count of its
 * keys is shown under it. A value out of its range is not taken.
 **/
BOOST_FIXTURE_TEST_CASE(a_number_is_dragged_and_keyed, Bench) {
    add("offset");
    one("edit offset", [this]() { drag(at("Y"), { 4.0F, 104.0F }); });
    BOOST_CHECK_GT(bent("Offset").numbers.at("y"), 0.9F);
    BOOST_CHECK_EQUAL(bent("Offset").numbers.at("x"), 1.0F);
    BOOST_CHECK(!wrote("1 key"));
    drag(at("Y"), { 4.0F, 9000.0F });
    BOOST_CHECK_LE(bent("Offset").numbers.at("y"), 10.0F);

    v3d::editor::scene::Timeline timeline = document->scene()->timeline();
    timeline.autoKey = true;
    document->scene()->timeline(timeline);
    drag(at("Z"), { 4.0F, 54.0F });
    BOOST_CHECK(document->scene()->curves(mesh("Cube")->id()).contains(deform::Stack::path(bent("Offset").id, "z")));
    BOOST_CHECK(wrote("1 key"));
    click(at("Keys", "Item"));
    BOOST_CHECK(wrote("Offset Z  1 key"));
}

/**
 * A blend shape is added of the shape of another mesh, and of a target the geometry has. The target
 * of one is chosen from a list. A mesh of other parts is not offered.
 **/
BOOST_FIXTURE_TEST_CASE(a_blend_shape_is_added, Bench) {
    one("add blend shape target", [this]() { pick({ .list = "Shape of", .name = "Twin", .after = "Add" }); });
    BOOST_CHECK_EQUAL(bent("Twin").target, "Twin");
    mesh("Twin")->geometry()->vertex(1)->point(glm::vec3(3.0F));
    mesh("Twin")->geometry()->touch();
    one("add blend shape target", [this]() { pick({ .list = "Shape of", .name = "Twin", .after = "Add" }); });
    BOOST_CHECK_EQUAL(bent("Twin.001").target, "Twin.001");
    one("use blend shape target", [this]() { pick({ .list = "Target", .name = "Twin", .after = "Twin.001" }); });
    BOOST_CHECK_EQUAL(bent("Twin.001").target, "Twin");
    one("edit twin", [this]() { drag(at("Weight", "Twin"), { 4.0F, 54.0F }); });
    BOOST_CHECK_GT(bent("Twin").numbers.at("weight"), 0.4F);
    one("use blend shape target", [this]() { pick({ .list = "Blend Shape", .name = "Twin.001", .after = "Add" }); });
    BOOST_CHECK_EQUAL(order().size(), 3U);
    click(at("Shape of", "Add"));
    BOOST_CHECK(!wrote("Plane"));
}

/**
 * A lattice is put round the mesh, which selects it. Its counts, its interpolation and a selected
 * point's offset are each changed there. Another mesh bends by it too.
 **/
BOOST_FIXTURE_TEST_CASE(a_lattice_is_added_and_changed, Bench) {
    const std::size_t depth = document->history()->undoDepth();
    pick({ .list = "Lattice", .name = "New Lattice", .after = "Add" });
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    BOOST_REQUIRE(lattice()->selected());
    BOOST_CHECK_EQUAL(bent("Lattice").item, lattice()->documentId());
    frame({});
    one("resize lattice", [this]() { pick({ .list = "Y", .name = "2", .after = "Points" }); });
    BOOST_TEST((lattice()->cage().counts() == v3d::editor::scene::item::lattice::Counts{ 3, 2, 3 }));
    one("interpolate lattice", [this]() { pick({ .list = "Interpolation", .name = "Trilinear", .after = "Points" }); });

    using v3d::editor::scene::item::Component;
    document->scene()->components().select(lattice()->id(), Component::Vertex, 7, true);
    frame({});
    one("edit point 7", [this]() { drag(at("Z", "Point 7"), { 4.0F, 54.0F }); });
    BOOST_CHECK_GT(lattice()->cage().offset(7).z, 0.4F);
    BOOST_CHECK_EQUAL(lattice()->cage().offset(7).x, 0.0F);
    document->scene()->components().select(lattice()->id(), Component::Vertex, 8, true);
    frame({});
    BOOST_CHECK(wrote("2 points are selected"));
    BOOST_CHECK(!wrote("Point 7"));

    // a curve names its point by number, so a keyed lattice keeps its counts
    BOOST_REQUIRE(document->key({ lattice() }, 1).has_value());
    frame({});
    const std::size_t keyed = document->history()->undoDepth();
    click(at("Y", "Points"));
    BOOST_CHECK(!wrote("16"));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), keyed);

    select("Twin");
    one("use lattice", [this]() { pick({ .list = "Lattice", .name = "Lattice", .after = "Add" }); });
    BOOST_CHECK_EQUAL(mesh("Twin")->deformers().deformers().size(), 1U);
}

/**
 * A deformer that names no lattice is given one from a list.
 **/
BOOST_FIXTURE_TEST_CASE(a_lattice_is_chosen, Bench) {
    BOOST_REQUIRE(document->deform(Deform::add(document->scene(), mesh("Cube"), "lattice", "Loose")).has_value());
    frame({});
    BOOST_CHECK(wrote("The scene has no lattice"));
    BOOST_REQUIRE(document->createLattice(Cage()).has_value());
    select("Cube");
    one("use lattice", [this]() { pick({ .list = "Lattice", .name = "Lattice", .after = "Loose" }); });
    BOOST_CHECK_EQUAL(bent("Loose").item, lattice()->documentId());
}

/**
 * A wrap is added from a list of the other meshes. One that no longer fits says why, and a button
 * binds it again. Its surface is changed from a list.
 **/
BOOST_FIXTURE_TEST_CASE(a_wrap_is_added_and_bound_again, Bench) {
    one("bind wrap", [this]() { pick({ .list = "Wrap Round", .name = "Plane", .after = "Add" }); });
    BOOST_CHECK_EQUAL(bent("Wrap").item, mesh("Plane")->documentId());
    const auto fits = [this]() { return deform::wrap::fitting(*document->scene(), *mesh("Cube"), bent("Wrap")).has_value(); };
    BOOST_REQUIRE(fits());

    select("Plane");
    document->scene()->components().select(mesh("Plane")->id(), v3d::editor::scene::item::Component::Face, 0, true);
    BOOST_REQUIRE(document->extrudeFaces().has_value());
    BOOST_REQUIRE(!fits());
    select("Cube");
    // the reason is wrapped to the panel, so its first words are looked for
    const std::string reason = deform::wrap::fitting(*document->scene(), *mesh("Cube"), bent("Wrap")).error().reason.substr(0, 10);
    const auto says = [this, &reason]() { return std::ranges::any_of(written, [&reason](const Written& each) { return each.text.starts_with(reason); }); };
    BOOST_CHECK(says());
    click(at("Bind Again"));
    BOOST_CHECK(fits());
    BOOST_CHECK(!says());
    BOOST_CHECK_EQUAL(document->history()->undo()->name(), "bind wrap");
    document->history()->redo();
    frame({});
    one("bind wrap", [this]() { pick({ .list = "Surface", .name = "Twin" }); });
    BOOST_CHECK_EQUAL(bent("Wrap").item, mesh("Twin")->documentId());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
