/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Layer.h>
#include <api/brep/Operations.h>
#include <api/brep/Primitives.h>
#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/store/Scene.h>
#include <vertical3d/tests/store/Scenes.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/quaternion.hpp>

namespace v3d::editor::store::scenes {
namespace {

BOOST_AUTO_TEST_CASE(store_round_trip_test) {
    const Scratch scratch("round_trip");
    const boost::shared_ptr<v3d::editor::scene::Scene> written = everyKind();
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *written).has_value());

    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());

    // every kind comes back, in its order, with its document id and the next id to give
    BOOST_REQUIRE_EQUAL(read.count(), 4U);
    for (std::size_t index = 0; index < read.count(); index++) {
        same(written->items()[index], read.items()[index]);
    }
    BOOST_CHECK_EQUAL(read.nextDocumentId(), written->nextDocumentId());
}

BOOST_AUTO_TEST_CASE(store_selection_not_saved_test) {
    const Scratch scratch("selection");
    const boost::shared_ptr<v3d::editor::scene::Scene> written = everyKind();
    for (const boost::shared_ptr<v3d::editor::scene::item::Item>& each : written->items()) {
        each->selected(true);
    }
    written->components().select(written->items()[0]->id(), v3d::editor::scene::item::Component::Face, 0, true);
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *written).has_value());

    // selection is where the user is rather than what the document holds
    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    BOOST_CHECK(read.selection().empty());
    BOOST_CHECK(!read.components().any(read.items()[0]->id()));
}

BOOST_AUTO_TEST_CASE(store_written_form_test) {
    const Scratch scratch("form");
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *everyKind()).has_value());

    // the header says what the database is, and which version of the tables it has
    BOOST_CHECK_EQUAL(query(scratch, "PRAGMA application_id"), v3d::editor::store::Scene::APPLICATION_ID);
    BOOST_CHECK_EQUAL(query(scratch, "PRAGMA user_version"), v3d::editor::store::Scene::SCHEMA_VERSION);

    // a row per item, each at its kind's version, and a geometry for each mesh, which the mesh
    // refers to. The geometry holds its three blobs, one for its texture coordinates, one for its
    // slots and one for its weight groups. Its counts match the mesh, and the mesh has none
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items"), 4);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items WHERE kind = 'mesh' AND type_version = 3"), 2);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry WHERE type_version = 4"), 2);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM buffers"), 0);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry_buffers"), 12);
    BOOST_CHECK_EQUAL(query(scratch,
        "SELECT count FROM geometry_buffers JOIN items ON items.payload ->> '$.geometry' = geometry_buffers.geometry "
        "WHERE position = 0 AND role = 'edges'"),
        static_cast<std::int64_t>(v3d::brep::cube()->edgeCount()));
    BOOST_CHECK_EQUAL(query(scratch,
        "SELECT length(data) FROM geometry_buffers JOIN items ON items.payload ->> '$.geometry' = geometry_buffers.geometry "
        "WHERE position = 0 AND role = 'vertices'"),
        static_cast<std::int64_t>(v3d::brep::cube()->vertexCount() * 12));

    // the texture coordinates are a corner's two floats after the attribute's domain, type and
    // name: 3, the corner, 6, a Uv, and 2, the length of "uv"
    const std::string corners = "SELECT %s FROM geometry_buffers JOIN items ON items.payload ->> '$.geometry' = geometry_buffers.geometry "
        "WHERE position = 0 AND role = 'attribute 0'";
    const auto of = [&corners](const std::string& column) { return std::string(corners).replace(corners.find("%s"), 2, column); };
    BOOST_CHECK_EQUAL(query(scratch, of("count")), static_cast<std::int64_t>(v3d::brep::cube()->edgeCount()));
    BOOST_CHECK_EQUAL(query(scratch, of("length(data)")), static_cast<std::int64_t>(14 + (v3d::brep::cube()->edgeCount() * 8)));
    BOOST_CHECK_EQUAL(query(scratch, of("hex(substr(data, 1, 14)) = '0300000006000000020000007576'")), 1);

    // every item's payload holds its rotation order by name
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items WHERE payload ->> '$.order' = 'XYZ'"), 4);

    // a payload is JSON that SQLite can read inside
    BOOST_CHECK_EQUAL(query(scratch,
        "SELECT payload ->> '$.intensity' FROM items WHERE kind = 'light'"), 40);
}

BOOST_AUTO_TEST_CASE(store_document_ids_test) {
    const Scratch scratch("ids");
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Light> first = boost::make_shared<v3d::editor::scene::item::Light>();
    const boost::shared_ptr<v3d::editor::scene::item::Light> second = boost::make_shared<v3d::editor::scene::item::Light>();
    scene.add(first);
    scene.add(second);
    scene.remove(second->id());

    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());

    // the id the removed light had is not given again, in this run or after a read
    BOOST_CHECK_EQUAL(read.items()[0]->documentId(), first->documentId());
    const boost::shared_ptr<v3d::editor::scene::item::Light> third = boost::make_shared<v3d::editor::scene::item::Light>();
    read.add(third);
    BOOST_CHECK_EQUAL(third->documentId(), second->documentId() + 1);
}

BOOST_AUTO_TEST_CASE(store_hierarchy_round_trip_test) {
    const Scratch scratch("hierarchy");
    const boost::shared_ptr<v3d::editor::scene::Scene> written = everyKind();
    const v3d::editor::scene::Items kinds = written->items();
    const boost::shared_ptr<v3d::editor::scene::item::Group> group = boost::make_shared<v3d::editor::scene::item::Group>();
    group->translation(glm::vec3(0.0F, 3.0F, 0.0F));
    group->rotation(glm::angleAxis(0.5F, glm::vec3(0.0F, 1.0F, 0.0F)));
    written->add(group);
    // the cube beneath the group, and the light beneath the cube, both added before it
    BOOST_REQUIRE(written->parent(kinds[0]->id(), group->id()));
    BOOST_REQUIRE(written->parent(kinds[2]->id(), kinds[0]->id()));

    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *written).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items WHERE parent IS NULL"), 3);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items WHERE kind = 'group' AND type_version = 2"), 1);

    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());

    // every item comes back with its parent, and so where it was in the world
    BOOST_REQUIRE_EQUAL(read.count(), 5U);
    const v3d::editor::scene::evaluation::Evaluation before = written->evaluate();
    const v3d::editor::scene::evaluation::Evaluation after = read.evaluate();
    for (std::size_t index = 0; index < read.count(); index++) {
        same(written->items()[index], read.items()[index]);
        const boost::shared_ptr<v3d::editor::scene::item::Item> parent = written->parent(written->items()[index]->id());
        const boost::shared_ptr<v3d::editor::scene::item::Item> back = read.parent(read.items()[index]->id());
        BOOST_REQUIRE_EQUAL(static_cast<bool>(parent), static_cast<bool>(back));
        if (parent) {
            BOOST_CHECK_EQUAL(parent->documentId(), back->documentId());
        }
        BOOST_CHECK(before.placed(written->items()[index]->id()).world == after.placed(read.items()[index]->id()).world);
    }
}

/**
 * Where each item is shown comes back as it was written, and a change to it alone writes the
 * item's row.
 **/
BOOST_AUTO_TEST_CASE(store_shown_round_trip_test) {
    const Scratch scratch("shown");
    const boost::shared_ptr<v3d::editor::scene::Scene> written = everyKind();
    const v3d::editor::scene::Items kinds = written->items();
    kinds[0]->shown({ .views = false, .renders = true });
    kinds[2]->shown({ .views = true, .renders = false });

    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *written).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items WHERE views = 0"), 1);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items WHERE renders = 0"), 1);

    kinds[1]->shown({ .views = false, .renders = false });
    BOOST_REQUIRE(store.write(scratch.path(), *written).has_value());
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items WHERE views = 0"), 2);

    v3d::editor::store::Scene reader(logger());
    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
    for (std::size_t index = 0; index < read.count(); index++) {
        BOOST_CHECK(read.items()[index]->shown() == kinds[index]->shown());
    }
}

/**
 * An item of each rotation order saves its order by name, and reads back in it. A change of
 * order alone writes the item's row.
 **/
BOOST_AUTO_TEST_CASE(store_rotation_order_round_trip_test) {
    const Scratch scratch("orders");
    v3d::editor::scene::Scene written;
    for (std::uint8_t number = 0; number < 6; number++) {
        const auto order = static_cast<v3d::editor::scene::item::Item::Order>(number);
        const boost::shared_ptr<v3d::editor::scene::item::Item> each =
            number % 2 == 0 ? boost::shared_ptr<v3d::editor::scene::item::Item>(item(v3d::brep::cube()))
                : boost::shared_ptr<v3d::editor::scene::item::Item>(boost::make_shared<v3d::editor::scene::item::Light>());
        each->order(order);
        each->rotation(v3d::editor::scene::fromEuler(glm::vec3(10.0F, 20.0F, 30.0F), order));
        written.add(each);
    }
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), written).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items WHERE payload ->> '$.order' = 'ZXY'"), 1);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(DISTINCT payload ->> '$.order') FROM items"), 6);

    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    BOOST_REQUIRE_EQUAL(read.count(), 6U);
    for (std::size_t index = 0; index < read.count(); index++) {
        same(written.items()[index], read.items()[index]);
    }

    read.items()[3]->order(v3d::editor::scene::item::Item::Order::XYZ);
    BOOST_REQUIRE(store.write(scratch.path(), read).has_value());
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    v3d::editor::store::Scene reader(logger());
    v3d::editor::scene::Scene again;
    BOOST_REQUIRE(reader.read(scratch.path(), &again).has_value());
    BOOST_CHECK(again.items()[3]->order() == v3d::editor::scene::item::Item::Order::XYZ);
    BOOST_CHECK(again.items()[2]->order() == v3d::editor::scene::item::Item::Order::YXZ);
}

/**
 * Mesh items that share a geometry save one record, which each refers to, and read back sharing
 * one geometry. An edit of it writes the record once, a copy of its own is a record of its own,
 * and a record no item refers to any more is deleted.
 **/
BOOST_AUTO_TEST_CASE(store_shared_geometry_round_trip_test) {
    const Scratch scratch("shared");
    v3d::editor::scene::Scene written;
    const boost::shared_ptr<v3d::brep::BRep> shared = v3d::brep::cube();
    written.add(item(shared));
    written.add(item(shared));
    written.add(item(v3d::brep::cone()));
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), written).has_value());
    BOOST_CHECK_EQUAL(store.written().geometries, 2U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry"), 2);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry_buffers"), 12);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry_buffers WHERE role = 'attribute 0'"), 2);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(DISTINCT payload ->> '$.geometry') FROM items"), 2);

    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    BOOST_REQUIRE_EQUAL(read.count(), 3U);
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> first = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(read.items()[0]);
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> second = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(read.items()[1]);
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> third = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(read.items()[2]);
    BOOST_REQUIRE(first && second && third);
    BOOST_CHECK(first->geometry() == second->geometry());
    BOOST_CHECK(first->geometry() != third->geometry());
    BOOST_CHECK_EQUAL(read.sharing(first->geometry().get()).size(), 2U);
    sameGeometry(*shared, *first->geometry());
    sameAttributes(*shared, *first->geometry());

    // an edit of the shared geometry writes its record once, and the row of each item that shows it
    first->geometry()->vertex(0)->point(glm::vec3(3.0F));
    first->geometry()->touch();
    BOOST_REQUIRE(store.write(scratch.path(), read).has_value());
    BOOST_CHECK_EQUAL(store.written().geometries, 1U);
    BOOST_CHECK_EQUAL(store.written().rows, 2U);
    v3d::editor::store::Scene reader(logger());
    v3d::editor::scene::Scene edited;
    BOOST_REQUIRE(reader.read(scratch.path(), &edited).has_value());
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> shows = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(edited.items()[1]);
    BOOST_CHECK(shows->geometry() == v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(edited.items()[0])->geometry());
    BOOST_CHECK(shows->geometry()->vertex(0)->point() == glm::vec3(3.0F));

    // a copy of its own is a new record, and the one it shared stays for the other item
    second->geometry(boost::make_shared<v3d::brep::BRep>(*second->geometry()));
    BOOST_REQUIRE(store.write(scratch.path(), read).has_value());
    BOOST_CHECK_EQUAL(store.written().geometries, 1U);
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry"), 3);
    BOOST_REQUIRE(reader.read(scratch.path(), &edited).has_value());
    BOOST_CHECK(v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(edited.items()[0])->geometry() !=
        v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(edited.items()[1])->geometry());

    // the record of the geometry no item shows any more is deleted, with its blobs
    read.remove(third->id());
    BOOST_REQUIRE(store.write(scratch.path(), read).has_value());
    BOOST_CHECK_EQUAL(store.written().geometries, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry"), 2);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry_buffers"), 12);
}

/**
 * A mesh holding an attribute of every type, on every domain, reads back with each in its
 * order and with its values. The mesh is extruded first, so its edges are not numbered as a
 * read numbers them.
 **/
BOOST_AUTO_TEST_CASE(store_attributes_round_trip_test) {
    const Scratch scratch("attributes");
    const boost::shared_ptr<v3d::brep::BRep> mesh = v3d::brep::cube();
    BOOST_REQUIRE(v3d::brep::extrudeFaces(*mesh, { 1 }).has_value());
    v3d::brep::Attributes& attributes = mesh->attributes();
    const v3d::brep::Attributes::Counts counts = mesh->counts();
    const auto add = [&](std::string_view name, v3d::brep::Domain domain, v3d::brep::Type type) {
        const std::expected<v3d::brep::Layer*, v3d::type::Failure> added =
            attributes.add(name, domain, type, counts.at(static_cast<std::size_t>(domain)));
        BOOST_REQUIRE(added.has_value());
        return *added;
    };
    // every value differs from its neighbours, so a value written for the wrong part is found
    const auto fill = [](v3d::brep::Layer* layer) {
        std::visit([](auto& values) {
            using Element = std::decay_t<decltype(values)>::value_type;
            for (std::size_t part = 0; part < values.size(); part++) {
                const float value = static_cast<float>(part) + 0.25F;
                if constexpr (std::is_same_v<Element, bool>) {
                    values[part] = part % 3 == 1;
                } else if constexpr (std::is_same_v<Element, std::int32_t>) {
                    values[part] = static_cast<std::int32_t>(part) - 7;
                } else if constexpr (std::is_same_v<Element, float>) {
                    values[part] = value;
                } else if constexpr (!std::is_same_v<Element, v3d::brep::weight::Influences>) {
                    values[part] = Element(value);
                    values[part][0] = -value;
                }
            }
        }, layer->values);
    };
    fill(add(v3d::brep::Attributes::SHARP, v3d::brep::Domain::Edge, v3d::brep::Type::Bool));
    fill(add(v3d::brep::Attributes::FLAT, v3d::brep::Domain::Face, v3d::brep::Type::Bool));
    fill(add(v3d::brep::Attributes::EDGE_CREASE, v3d::brep::Domain::Edge, v3d::brep::Type::Float));
    fill(add(v3d::brep::Attributes::POINT_CREASE, v3d::brep::Domain::Point, v3d::brep::Type::Float));
    fill(add(v3d::brep::Attributes::COLOR, v3d::brep::Domain::Corner, v3d::brep::Type::Color));
    fill(add("material", v3d::brep::Domain::Face, v3d::brep::Type::Int));
    fill(add("weight", v3d::brep::Domain::Point, v3d::brep::Type::Float4));
    fill(add("rest", v3d::brep::Domain::Point, v3d::brep::Type::Float3));
    fill(add("offset", v3d::brep::Domain::Edge, v3d::brep::Type::Float2));
    fill(add("uv_ao", v3d::brep::Domain::Corner, v3d::brep::Type::Uv));
    fill(attributes.find(v3d::brep::Attributes::UV));
    mesh->touch();

    v3d::editor::scene::Scene written;
    written.add(item(mesh));
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), written).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry_buffers"), 16);

    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    BOOST_REQUIRE_EQUAL(read.count(), 1U);
    same(written.items()[0], read.items()[0]);
    const v3d::brep::BRep& again = *v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(read.items()[0])->geometry();
    BOOST_CHECK(again.validateStrict().has_value());

    // a change to an attribute alone writes the geometry again
    v3d::brep::BRep& shown = *v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(read.items()[0])->geometry();
    (*shown.attributes().values<float>(v3d::brep::Attributes::POINT_CREASE))[2] = 10.0F;
    shown.touch();
    BOOST_REQUIRE(store.write(scratch.path(), read).has_value());
    BOOST_CHECK_EQUAL(store.written().geometries, 1U);
    v3d::editor::store::Scene reader(logger());
    v3d::editor::scene::Scene changed;
    BOOST_REQUIRE(reader.read(scratch.path(), &changed).has_value());
    same(read.items()[0], changed.items()[0]);
}

BOOST_AUTO_TEST_CASE(store_curve_round_trip_test) {
    // a curve item of each type, one rendering and placed, comes back as it was written
    const Scratch scratch("curves");
    v3d::editor::scene::Scene written;
    for (const v3d::editor::scene::item::CurveType type : { v3d::editor::scene::item::CurveType::Poly, v3d::editor::scene::item::CurveType::Bezier,
        v3d::editor::scene::item::CurveType::CatmullRom, v3d::editor::scene::item::CurveType::Nurbs }) {
        written.add(v3d::editor::scene::item::create_curve(type));
    }
    const boost::shared_ptr<v3d::editor::scene::item::Curve> placed = v3d::editor::scene::item::as<v3d::editor::scene::item::Curve>(written.items()[1]);
    placed->translation(glm::vec3(1.0F, 2.0F, 3.0F));
    placed->style({ .renders = true, .width = 0.5F });
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), written).has_value());

    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    BOOST_REQUIRE_EQUAL(read.count(), 4U);
    for (std::size_t index = 0; index < read.count(); index++) {
        same(written.items()[index], read.items()[index]);
    }
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items WHERE kind = 'curve' AND type_version = 2"), 4);

    // a change to one curve's geometry writes that item again
    placed->geometry()->resolution(3);
    BOOST_REQUIRE(store.write(scratch.path(), written).has_value());
    v3d::editor::scene::Scene again;
    BOOST_REQUIRE(store.read(scratch.path(), &again).has_value());
    BOOST_CHECK_EQUAL(v3d::editor::scene::item::as<v3d::editor::scene::item::Curve>(again.items()[1])->geometry()->resolution(), 3U);
}

BOOST_AUTO_TEST_CASE(store_animation_round_trip_test) {
    const Scratch scratch("animation");
    const boost::shared_ptr<v3d::editor::scene::Scene> written = everyKind();
    const v3d::editor::scene::Items kinds = written->items();
    const std::vector<v3d::animation::Curve::Key> keys{
        { .frame = 1.0F, .value = 0.0F, .interpolation = v3d::animation::Curve::Interpolation::Step },
        { .frame = 8.5F, .value = 2.0F, .in = 0.5F, .out = -1.0F, .automatic = false },
        { .frame = 20.0F, .value = 5.0F } };
    const v3d::animation::Curve shaped(keys);
    v3d::animation::Curve fade;
    fade.set(2.0F, 40.0F);
    fade.set(12.0F, 0.0F);
    BOOST_REQUIRE(written->curve(kinds[0]->id(), "translation.y", shaped));
    BOOST_REQUIRE(written->curve(kinds[2]->id(), "emission.intensity", fade));
    written->timeline({ .rate = 30.0F, .start = 2, .end = 48, .frame = 7, .autoKey = true });

    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *written).has_value());
    BOOST_CHECK_EQUAL(store.written().curves, 2U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM curves"), 2);

    // every curve comes back key for key, with the timeline. The items hold the values they
    // were written with, and an evaluation of the frame shows the curves
    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    BOOST_CHECK(read.timeline() == written->timeline());
    BOOST_REQUIRE_EQUAL(read.curves(read.items()[0]->id()).size(), 1U);
    BOOST_CHECK(read.curves(read.items()[0]->id()).at("translation.y") == shaped);
    BOOST_CHECK(read.curves(read.items()[2]->id()).at("emission.intensity") == fade);
    BOOST_CHECK(read.items()[0]->translation() == kinds[0]->translation());
    const v3d::editor::scene::evaluation::Evaluation evaluation = read.evaluate();
    BOOST_CHECK_EQUAL(evaluation.pose(*read.items()[0]).placement.position.y, 0.0F);
    BOOST_CHECK_CLOSE(evaluation.pose(*read.items()[2]).emission.intensity, fade.sample(7.0F), 0.001F);

    // the read is what the store remembers, so writing it back writes nothing
    BOOST_REQUIRE(store.write(scratch.path(), read).has_value());
    BOOST_CHECK_EQUAL(store.written().rows, 0U);
    BOOST_CHECK_EQUAL(store.written().curves, 0U);
}

BOOST_AUTO_TEST_CASE(store_render_settings_test) {
    const Scratch scratch("render_settings");
    const boost::shared_ptr<v3d::editor::scene::Scene> written = everyKind();
    v3d::editor::scene::RenderSettings settings;
    settings.size = glm::uvec2(1280, 720);
    settings.samples = 5;
    settings.device = v3d::editor::scene::RenderSettings::Device::Gpu;
    written->renderSettings(settings);

    // the render settings come back as they were written
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *written).has_value());
    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    BOOST_CHECK(read.renderSettings() == settings);

    // a hider an older build wrote is passed over, whatever it names, and the other settings
    // read as they were
    for (const char* const hider : { "hidden", "raytrace", "scanline" }) {
        alter(scratch, std::string("INSERT OR REPLACE INTO meta VALUES ('render_hider', '") + hider + "')");
        v3d::editor::scene::Scene older;
        BOOST_REQUIRE_MESSAGE(store.read(scratch.path(), &older).has_value(), hider);
        BOOST_CHECK_MESSAGE(older.renderSettings() == settings, hider);
    }

    // and a document that holds none reads with the defaults
    alter(scratch, "DELETE FROM meta WHERE key LIKE 'render_%'");
    v3d::editor::scene::Scene plain;
    BOOST_REQUIRE(store.read(scratch.path(), &plain).has_value());
    BOOST_CHECK(plain.renderSettings() == v3d::editor::scene::RenderSettings());
}

BOOST_AUTO_TEST_CASE(store_length_unit_test) {
    const Scratch scratch("length_unit");
    const boost::shared_ptr<v3d::editor::scene::Scene> written = everyKind();
    written->length(v3d::editor::scene::Length::Centimetre);

    // the unit comes back as it was written
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *written).has_value());
    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    BOOST_CHECK(read.length() == v3d::editor::scene::Length::Centimetre);

    // a document that names none measures in metres
    alter(scratch, "DELETE FROM meta WHERE key = 'length_unit'");
    v3d::editor::scene::Scene plain;
    BOOST_REQUIRE(store.read(scratch.path(), &plain).has_value());
    BOOST_CHECK(plain.length() == v3d::editor::scene::Length::Metre);

    // and one that names a unit this build does not have is refused
    alter(scratch, "INSERT INTO meta (key, value) VALUES ('length_unit', 'furlong')");
    v3d::editor::scene::Scene refused;
    BOOST_CHECK(!store.read(scratch.path(), &refused).has_value());
}

BOOST_AUTO_TEST_CASE(store_length_unit_symbols_test) {
    // every unit's symbol names it again, and its metres are exact
    for (const v3d::editor::scene::Length unit : v3d::editor::scene::LENGTHS) {
        BOOST_CHECK(v3d::editor::scene::lengthOf(v3d::editor::scene::symbol(unit)) == unit);
    }
    BOOST_CHECK(!v3d::editor::scene::lengthOf("furlong"));
    BOOST_CHECK_EQUAL(v3d::editor::scene::metres(v3d::editor::scene::Length::Inch), 0.0254);
    BOOST_CHECK_EQUAL(v3d::editor::scene::metres(v3d::editor::scene::Length::Foot), 0.3048);
}

};  // namespace
};  // namespace v3d::editor::store::scenes
