/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Operations.h>
#include <api/brep/Primitives.h>
#include <api/brep/Slots.h>
#include <api/brep/Topology.h>
#include <api/type/Failure.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::brep::Attributes;
using v3d::brep::BRep;
using v3d::brep::Index;
using v3d::brep::slotOf;

/**
 * The slot each face is in, with NO_SLOT for none.
 **/
std::vector<std::int32_t> slotsOf(const BRep& mesh) {
    std::vector<std::int32_t> found;
    for (Index face = 0; face < mesh.faceCount(); face++) {
        const std::optional<Index> slot = slotOf(mesh, face);
        found.push_back(slot ? static_cast<std::int32_t>(*slot) : v3d::brep::NO_SLOT);
    }
    return found;
}

/**
 * A cube with two slots, body and trim. Face 0 is in trim, face 5 in none and the rest in body.
 **/
boost::shared_ptr<BRep> trimmed() {
    const boost::shared_ptr<BRep> mesh = v3d::brep::cube();
    BOOST_REQUIRE(v3d::brep::addSlot(*mesh, "body").has_value());
    BOOST_REQUIRE(v3d::brep::addSlot(*mesh, "trim").has_value());
    BOOST_REQUIRE(v3d::brep::setSlot(*mesh, { 1, 2, 3, 4 }, 0).has_value());
    BOOST_REQUIRE(v3d::brep::setSlot(*mesh, { 0 }, 1).has_value());
    return mesh;
}

/**
 * A face is put in a slot and taken out of it, and a mesh whose faces are in no slot has no
 * attribute for them.
 **/
BOOST_AUTO_TEST_CASE(brep_set_slot_test) {
    const boost::shared_ptr<BRep> mesh = v3d::brep::cube();
    BOOST_CHECK((slotsOf(*mesh) == std::vector<std::int32_t>(6, v3d::brep::NO_SLOT)));
    BOOST_CHECK(!v3d::brep::setSlot(*mesh, { 0 }, 0).has_value());

    // a slot is added with no face in it
    const std::uint64_t before = mesh->changes();
    BOOST_CHECK_EQUAL(v3d::brep::addSlot(*mesh, "body").value_or(9), 0U);
    BOOST_CHECK_GT(mesh->changes(), before);
    BOOST_CHECK((slotsOf(*mesh) == std::vector<std::int32_t>(6, v3d::brep::NO_SLOT)));
    BOOST_CHECK(!v3d::brep::setSlot(*mesh, { 0 }, std::nullopt).value_or(true));
    BOOST_CHECK(mesh->attributes().find(Attributes::MATERIAL) == nullptr);

    BOOST_CHECK(v3d::brep::setSlot(*mesh, { 2, 3 }, 0).value_or(false));
    BOOST_CHECK((slotsOf(*mesh) == std::vector<std::int32_t>{ -1, -1, 0, 0, -1, -1 }));
    BOOST_CHECK(!v3d::brep::setSlot(*mesh, { 2 }, 0).value_or(true));
    BOOST_CHECK(v3d::brep::setSlot(*mesh, { 2 }, std::nullopt).value_or(false));
    BOOST_CHECK((slotsOf(*mesh) == std::vector<std::int32_t>{ -1, -1, -1, 0, -1, -1 }));
    BOOST_CHECK(mesh->validateStrict().has_value());

    BOOST_CHECK(!v3d::brep::setSlot(*mesh, { 6 }, 0).has_value());
    BOOST_CHECK(!slotOf(*mesh, 6));
}

/**
 * A number that names no slot puts its face in none, and stays in none when a slot is added.
 **/
BOOST_AUTO_TEST_CASE(brep_slot_out_of_range_test) {
    const boost::shared_ptr<BRep> mesh = trimmed();
    std::vector<std::int32_t>& numbers = *mesh->attributes().values<std::int32_t>(Attributes::MATERIAL);
    numbers[4] = 2;
    BOOST_CHECK(mesh->validate().has_value());
    BOOST_CHECK(!slotOf(*mesh, 4));
    BOOST_CHECK_EQUAL(v3d::brep::addSlot(*mesh, "glass").value_or(9), 2U);
    BOOST_CHECK((slotsOf(*mesh) == std::vector<std::int32_t>{ 1, 0, 0, 0, -1, -1 }));
}

/**
 * Every slot has a name, and no two share one.
 **/
BOOST_AUTO_TEST_CASE(brep_slot_names_test) {
    const boost::shared_ptr<BRep> mesh = trimmed();
    BOOST_CHECK(!v3d::brep::addSlot(*mesh, "").has_value());
    BOOST_CHECK(!v3d::brep::addSlot(*mesh, "trim").has_value());
    BOOST_CHECK(!v3d::brep::renameSlot(*mesh, 0, "trim").has_value());
    BOOST_CHECK(!v3d::brep::renameSlot(*mesh, 0, "").has_value());
    BOOST_CHECK(!v3d::brep::renameSlot(*mesh, 2, "glass").has_value());
    BOOST_CHECK(v3d::brep::renameSlot(*mesh, 1, "trim").has_value());
    BOOST_CHECK(v3d::brep::renameSlot(*mesh, 1, "edging").has_value());
    BOOST_CHECK((mesh->slots() == std::vector<std::string>{ "body", "edging" }));
    BOOST_CHECK((slotsOf(*mesh) == std::vector<std::int32_t>{ 1, 0, 0, 0, 0, -1 }));

    mesh->slots() = { "body", "body" };
    BOOST_CHECK(!mesh->validate().has_value());
    mesh->slots() = { "body", "" };
    BOOST_CHECK(!mesh->validate().has_value());
}

/**
 * Removing a slot leaves its faces in none and every other face in its own.
 **/
BOOST_AUTO_TEST_CASE(brep_remove_slot_test) {
    const boost::shared_ptr<BRep> mesh = trimmed();
    BOOST_CHECK(!v3d::brep::removeSlot(*mesh, 2).has_value());
    BOOST_CHECK(v3d::brep::removeSlot(*mesh, 0).has_value());
    BOOST_CHECK((mesh->slots() == std::vector<std::string>{ "trim" }));
    BOOST_CHECK((slotsOf(*mesh) == std::vector<std::int32_t>{ 0, -1, -1, -1, -1, -1 }));
    BOOST_CHECK(v3d::brep::removeSlot(*mesh, 0).has_value());
    BOOST_CHECK(mesh->attributes().find(Attributes::MATERIAL) == nullptr);
}

/**
 * An attribute of the slots' name that holds something else puts no face in a slot, and is not
 * overwritten.
 **/
BOOST_AUTO_TEST_CASE(brep_slot_misfit_test) {
    const boost::shared_ptr<BRep> mesh = v3d::brep::cube();
    std::ignore = mesh->attributes().add(Attributes::MATERIAL, v3d::brep::Domain::Corner, v3d::brep::Type::Int, mesh->edgeCount());
    mesh->slots() = { "body" };
    BOOST_CHECK(!slotOf(*mesh, 0));
    BOOST_CHECK(!v3d::brep::addSlot(*mesh, "trim").has_value());
    BOOST_CHECK(!v3d::brep::setSlot(*mesh, { 0 }, 0).has_value());
    BOOST_CHECK(!v3d::brep::removeSlot(*mesh, 0).has_value());
    BOOST_CHECK((mesh->slots() == std::vector<std::string>{ "body" }));
}

/**
 * Every operation keeps the slots, keeps each face in its own and puts a new face in the slot of
 * the face it came from.
 **/
BOOST_AUTO_TEST_CASE(brep_operations_keep_slots_test) {
    const std::vector<std::int32_t> held{ 1, 0, 0, 0, 0, -1 };
    const std::vector<std::string> names{ "body", "trim" };
    const auto keeps = [&held, &names](const BRep& mesh) {
        const std::vector<std::int32_t> now = slotsOf(mesh);
        BOOST_CHECK(mesh.validateStrict().has_value());
        BOOST_CHECK(mesh.slots() == names);
        BOOST_REQUIRE_GE(now.size(), held.size());
        BOOST_CHECK((std::vector<std::int32_t>(now.begin(), now.begin() + 6) == held));
    };

    const boost::shared_ptr<BRep> split = trimmed();
    BOOST_REQUIRE(v3d::brep::splitEdge(*split, 0).has_value());
    keeps(*split);

    for (const Index face : { Index{ 0 }, Index{ 1 }, Index{ 5 } }) {
        BOOST_TEST_CONTEXT("face " << face) {
            const boost::shared_ptr<BRep> halved = trimmed();
            const std::vector<Index> loop = v3d::brep::faceLoop(*halved, face);
            const std::expected<Index, v3d::type::Failure> half =
                v3d::brep::splitFace(*halved, face, halved->edge(loop[0])->vertex(), halved->edge(loop[2])->vertex());
            BOOST_REQUIRE(half.has_value());
            keeps(*halved);
            BOOST_CHECK(slotOf(*halved, *half) == slotOf(*halved, face));

            const boost::shared_ptr<BRep> extruded = trimmed();
            const std::expected<std::vector<Index>, v3d::type::Failure> ring = v3d::brep::extrudeFaces(*extruded, { face });
            BOOST_REQUIRE(ring.has_value());
            keeps(*extruded);
            for (const Index quad : *ring) {
                BOOST_CHECK(slotOf(*extruded, quad) == slotOf(*extruded, face));
            }

            const boost::shared_ptr<BRep> inset = trimmed();
            const std::expected<std::vector<Index>, v3d::type::Failure> frame = v3d::brep::insetFaces(*inset, { face }, 0.25F);
            BOOST_REQUIRE(frame.has_value());
            keeps(*inset);
            for (const Index quad : *frame) {
                BOOST_CHECK(slotOf(*inset, quad) == slotOf(*inset, face));
            }
        }
    }
}

/**
 * A merge of vertices that takes a face away keeps the slots and renumbers the faces left with
 * their own.
 **/
BOOST_AUTO_TEST_CASE(brep_merge_keeps_slots_test) {
    const boost::shared_ptr<BRep> mesh = trimmed();
    const std::expected<std::vector<Index>, v3d::type::Failure> ring = v3d::brep::extrudeFaces(*mesh, { 0 });
    BOOST_REQUIRE(ring.has_value());
    std::vector<Index> corners;
    for (const Index edge : v3d::brep::faceLoop(*mesh, 0)) {
        corners.push_back(mesh->edge(edge)->vertex());
    }

    // the extruded face goes to a point, and its four sides stay in its slot
    BOOST_REQUIRE(v3d::brep::mergeVertices(*mesh, corners).has_value());
    BOOST_CHECK((mesh->slots() == std::vector<std::string>{ "body", "trim" }));
    BOOST_CHECK((slotsOf(*mesh) == std::vector<std::int32_t>{ 0, 0, 0, 0, -1, 1, 1, 1, 1 }));
}

/**
 * A copy and a snapshot hold the slots.
 **/
BOOST_AUTO_TEST_CASE(brep_snapshot_keeps_slots_test) {
    const boost::shared_ptr<BRep> mesh = trimmed();
    const boost::shared_ptr<BRep> copy = boost::make_shared<BRep>(*mesh);
    const BRep::Snapshot before = mesh->snapshot();
    BOOST_REQUIRE(v3d::brep::removeSlot(*mesh, 0).has_value());
    BOOST_CHECK((copy->slots() == std::vector<std::string>{ "body", "trim" }));
    BOOST_CHECK((slotsOf(*copy) == std::vector<std::int32_t>{ 1, 0, 0, 0, 0, -1 }));
    mesh->restore(before);
    BOOST_CHECK(mesh->slots() == copy->slots());
    BOOST_CHECK(slotsOf(*mesh) == slotsOf(*copy));
}

};  // namespace
