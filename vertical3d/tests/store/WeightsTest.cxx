/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Scenes.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Layer.h>
#include <api/brep/Primitives.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Influence.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Scene.h>

#include <cstddef>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::editor::store::scenes {
namespace {

using Lists = std::vector<v3d::brep::weight::Influences>;

/**
 * A plane, whose attribute 1 is its weights: one point in both of its groups, one in the first, one
 * in the second and one in none. A third group has no point in it.
 **/
boost::shared_ptr<v3d::brep::BRep> weighted() {
    const boost::shared_ptr<v3d::brep::BRep> mesh = v3d::brep::plane();
    BOOST_REQUIRE_EQUAL(mesh->vertexCount(), 4U);
    BOOST_REQUIRE_EQUAL(mesh->attributes().layers().size(), 1U);
    mesh->groups() = { "arm.L", "hand", "spare" };
    const auto added = mesh->attributes().add(v3d::brep::Attributes::WEIGHTS, v3d::brep::Domain::Point, v3d::brep::Type::Weights, 4);
    BOOST_REQUIRE(added.has_value());
    (*added)->values = Lists{ { { 0, 0.1F }, { 1, 0.9F } }, { { 0, 1.0F } }, {}, { { 1, 0.375F } } };
    BOOST_REQUIRE(mesh->validate().has_value());
    return mesh;
}

/**
 * The geometry of a scene's item at a place.
 **/
boost::shared_ptr<v3d::brep::BRep> shown(const v3d::editor::scene::Scene& scene, std::size_t place) {
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(scene.items().at(place));
    BOOST_REQUIRE(mesh);
    return mesh->geometry();
}

/**
 * Weights and groups read back exactly, for two items that share the geometry. A change of one
 * weight writes the geometry again.
 **/
BOOST_AUTO_TEST_CASE(store_saves_weights_test) {
    const Scratch scratch("weights");
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::brep::BRep> mesh = weighted();
    scene.add(item(mesh));
    scene.add(item(mesh));
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    // the header, the name, four counts, and four influences of a group and a weight
    BOOST_CHECK_EQUAL(query(scratch, "SELECT length(data) FROM geometry_buffers WHERE role = 'attribute 1'"), 12 + 7 + 16 + 32);

    v3d::editor::store::Scene reader(logger());
    const auto kept = [&]() {
        v3d::editor::scene::Scene read;
        BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
        BOOST_REQUIRE_EQUAL(read.count(), 2U);
        BOOST_CHECK(shown(read, 0) == shown(read, 1));
        BOOST_CHECK(shown(read, 0)->groups() == mesh->groups());
        const Lists* lists = shown(read, 0)->attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
        BOOST_REQUIRE(lists != nullptr);
        BOOST_CHECK(*lists == *mesh->attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS));
    };
    kept();

    BOOST_REQUIRE(v3d::brep::weight::set(*mesh, { 2 }, 2, 0.6F, {}).has_value());
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().geometries, 1U);
    kept();
}

/**
 * A geometry at version 3 has no weight groups, and reads with none. The first write rewrites it at
 * the version this build writes.
 **/
BOOST_AUTO_TEST_CASE(store_reads_and_rewrites_geometry_version_3_test) {
    const Scratch scratch("geometry_version_3");
    v3d::editor::scene::Scene written;
    const boost::shared_ptr<v3d::brep::BRep> plane = v3d::brep::plane();
    plane->slots() = { "Paint" };
    written.add(item(plane));
    v3d::editor::store::Scene writer(logger());
    BOOST_REQUIRE(writer.write(scratch.path(), written).has_value());
    alter(scratch, "UPDATE geometry SET type_version = 3; DELETE FROM geometry_buffers WHERE role = 'groups'");

    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    BOOST_REQUIRE(store.read(scratch.path(), &scene).has_value());
    BOOST_CHECK(shown(scene, 0)->groups().empty());
    sameGeometry(*plane, *shown(scene, 0));
    sameAttributes(*plane, *shown(scene, 0));

    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK_EQUAL(store.written().geometries, 1U);
    BOOST_CHECK_EQUAL(store.written().rows, 0U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry WHERE type_version = 4"), 1);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry_buffers WHERE role = 'groups'"), 1);
}

/**
 * Weights a mesh could not hold, and groups that do not fit them, are refused with their document.
 **/
BOOST_AUTO_TEST_CASE(store_refuses_damaged_weights_test) {
    // the weights' blob is 19 bytes of header and name, the counts 2, 1, 0 and 1, the groups 0, 1,
    // 0 and 1, then the weights
    const auto with = [](int at, const std::string& hex) {
        return "UPDATE geometry_buffers SET data = unhex(hex(substr(data, 1, " + std::to_string(at) + ")) || '" + hex + "' || hex(substr(data, " +
            std::to_string(at + 5) + "))) WHERE role = 'attribute 1'";
    };
    const std::vector<std::vector<std::string>> damages = {
        { "it does not have its weight groups", "DELETE FROM geometry_buffers WHERE role = 'groups'" },
        { "its weight groups do not fill their blob exactly", "UPDATE geometry_buffers SET count = count + 1 WHERE role = 'groups'" },
        { "blobs its version does not define", "UPDATE geometry SET type_version = 3" },
        { "domain or type is not one there is",
            "UPDATE geometry SET type_version = 3; DELETE FROM geometry_buffers WHERE role = 'groups'" },
        { "weight group", "UPDATE geometry_buffers SET count = 1, data = X'0100000061' WHERE role = 'groups'" },
        { "an attribute does not fill its blob exactly", with(19, "03000000") },
        { "an attribute does not fill its blob exactly", with(19, "FFFFFFFF") },
        { "an attribute does not fill its blob exactly", "UPDATE geometry_buffers SET count = 99 WHERE role = 'attribute 1'" },
        { "an attribute does not fill its blob exactly",
            "UPDATE geometry_buffers SET data = substr(data, 1, length(data) - 1) WHERE role = 'attribute 1'" },
        { "are not in order", with(39, "00000000") },
        { "weight group", with(47, "07000000") },
        { "is not above 0 and at most 1", with(51, "0000C07F") },
        { "is not above 0 and at most 1", with(51, "00000000") },
    };
    for (const std::vector<std::string>& damage : damages) {
        BOOST_TEST_CONTEXT(damage[0] << " by " << damage[1]) {
            const Scratch scratch("weights_damaged");
            v3d::editor::scene::Scene written;
            written.add(item(weighted()));
            v3d::editor::store::Scene store(logger());
            BOOST_REQUIRE(store.write(scratch.path(), written).has_value());
            alter(scratch, damage[1]);
            v3d::editor::scene::Scene read;
            const auto done = store.read(scratch.path(), &read);
            BOOST_REQUIRE(!done.has_value());
            BOOST_TEST_INFO(done.error().reason);
            BOOST_CHECK_NE(done.error().reason.find(damage[0]), std::string::npos);
        }
    }
}

};  // namespace
};  // namespace v3d::editor::store::scenes
