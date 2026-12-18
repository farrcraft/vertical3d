/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Primitives.h>
#include <api/brep/Vertex.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <set>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::brep::Attributes;
using v3d::brep::Domain;
using v3d::brep::Layer;
using v3d::brep::Type;

/**
 * The reason a check gave, or nothing when it passed.
 **/
std::string reason(const std::expected<void, v3d::type::Failure>& checked) {
    return checked ? std::string() : checked.error().reason;
}

/**
 * Counts with a number of parts on one domain and none on the others.
 **/
Attributes::Counts only(Domain domain, std::size_t count) {
    Attributes::Counts counts{};
    counts[static_cast<std::size_t>(domain)] = count;
    return counts;
}

BOOST_AUTO_TEST_CASE(attributes_add_and_find_test) {
    Attributes attributes;
    const std::expected<Layer*, v3d::type::Failure> uv = attributes.add("uv", Domain::Corner, Type::Uv, 3);
    BOOST_REQUIRE(uv.has_value());
    BOOST_CHECK_EQUAL((*uv)->size(), 3U);

    // the values are held as the type's element, and are zero to start with
    const std::vector<glm::vec2>* values = attributes.values<glm::vec2>("uv");
    BOOST_REQUIRE(values != nullptr);
    BOOST_CHECK((values->at(2) == glm::vec2(0.0F)));
    BOOST_CHECK(attributes.values<glm::vec3>("uv") == nullptr);
    BOOST_CHECK(attributes.values<glm::vec2>("st") == nullptr);

    // a second add of the same attribute keeps it, and one of another type is refused
    (*attributes.values<glm::vec2>("uv"))[1] = glm::vec2(0.5F);
    BOOST_CHECK(attributes.add("uv", Domain::Corner, Type::Uv, 3).has_value());
    BOOST_CHECK((attributes.values<glm::vec2>("uv")->at(1) == glm::vec2(0.5F)));
    const std::expected<Layer*, v3d::type::Failure> clash = attributes.add("uv", Domain::Point, Type::Uv, 3);
    BOOST_REQUIRE(!clash.has_value());
    BOOST_CHECK_EQUAL(clash.error().reason, "the mesh already has an attribute uv of another domain or type");
    BOOST_CHECK(!attributes.add("", Domain::Point, Type::Bool, 1).has_value());

    // a Uv and a Float2 hold the same values, and the first of a type is found by its type
    BOOST_REQUIRE(attributes.add("offset", Domain::Corner, Type::Float2, 3).has_value());
    BOOST_CHECK_EQUAL(attributes.first(Domain::Corner, Type::Float2)->name, "offset");
    BOOST_CHECK_EQUAL(attributes.first(Domain::Corner, Type::Uv)->name, "uv");
    BOOST_CHECK(attributes.first(Domain::Point, Type::Uv) == nullptr);

    // the attributes keep the order they were added in
    BOOST_REQUIRE_EQUAL(attributes.layers().size(), 2U);
    BOOST_CHECK_EQUAL(attributes.layers()[0].name, "uv");
    BOOST_CHECK(attributes.remove("uv"));
    BOOST_CHECK(!attributes.remove("uv"));
    BOOST_CHECK_EQUAL(attributes.layers().size(), 1U);
}

BOOST_AUTO_TEST_CASE(attributes_grow_select_copy_test) {
    Attributes attributes;
    BOOST_REQUIRE(attributes.add("weight", Domain::Point, Type::Float, 0).has_value());
    BOOST_REQUIRE(attributes.add("pinned", Domain::Point, Type::Bool, 0).has_value());
    BOOST_REQUIRE(attributes.add("flat", Domain::Face, Type::Bool, 0).has_value());
    for (int point = 0; point < 4; point++) {
        attributes.grow(Domain::Point);
        attributes.values<float>("weight")->back() = static_cast<float>(point);
    }
    BOOST_CHECK_EQUAL(attributes.find("pinned")->size(), 4U);
    BOOST_CHECK_EQUAL(attributes.find("flat")->size(), 0U);

    // a copy carries every attribute on the domain
    (*attributes.values<bool>("pinned"))[1] = true;
    attributes.copyPart(Domain::Point, 1, 3);
    BOOST_CHECK_EQUAL(attributes.values<float>("weight")->at(3), 1.0F);
    BOOST_CHECK(attributes.values<bool>("pinned")->at(3));

    // a selection keeps the values asked for, in the order asked
    attributes.select(Domain::Point, { 2, 0 });
    BOOST_CHECK((*attributes.values<float>("weight") == std::vector<float>{ 2.0F, 0.0F }));
    BOOST_CHECK_EQUAL(attributes.find("pinned")->size(), 2U);

    attributes.reset(Domain::Point, 3);
    BOOST_CHECK((*attributes.values<float>("weight") == std::vector<float>(3, 0.0F)));
}

BOOST_AUTO_TEST_CASE(attributes_blend_test) {
    Attributes attributes;
    BOOST_REQUIRE(attributes.add("uv", Domain::Corner, Type::Uv, 4).has_value());
    BOOST_REQUIRE(attributes.add("pinned", Domain::Corner, Type::Bool, 4).has_value());
    BOOST_REQUIRE(attributes.add("id", Domain::Corner, Type::Int, 4).has_value());
    BOOST_REQUIRE(attributes.add("flat", Domain::Face, Type::Bool, 1).has_value());
    std::vector<glm::vec2>& uvs = *attributes.values<glm::vec2>("uv");
    uvs = { glm::vec2(0.0F), glm::vec2(1.0F, 0.0F), glm::vec2(1.0F), glm::vec2(0.0F, 1.0F) };
    (*attributes.values<bool>("pinned"))[1] = true;
    *attributes.values<std::int32_t>("id") = { 10, 11, 12, 13 };
    (*attributes.values<bool>("flat"))[0] = true;

    // corner 0 and corner 1 each become a blend of the other and a third, and both are made from
    // the values before the call, not from each other's new value
    attributes.blend(Domain::Corner, { Attributes::Blend{ .into = 0, .from = { { 1, 0.25F }, { 2, 0.75F } } },
        Attributes::Blend{ .into = 1, .from = { { 0, 0.5F }, { 3, 0.5F } } }, Attributes::Blend{ .into = 3, .from = {} } });
    const std::vector<glm::vec2>& blended = *attributes.values<glm::vec2>("uv");
    BOOST_CHECK((blended[0] == glm::vec2(1.0F, 0.75F)));
    BOOST_CHECK((blended[1] == glm::vec2(0.0F, 0.5F)));
    BOOST_CHECK((blended[3] == glm::vec2(0.0F)));

    // a Bool or an Int takes the heaviest part's value, the first of those that tie
    BOOST_CHECK(!attributes.values<bool>("pinned")->at(0));
    BOOST_CHECK(!attributes.values<bool>("pinned")->at(1));
    BOOST_CHECK_EQUAL(attributes.values<std::int32_t>("id")->at(0), 12);
    BOOST_CHECK_EQUAL(attributes.values<std::int32_t>("id")->at(1), 10);
    BOOST_CHECK_EQUAL(attributes.values<std::int32_t>("id")->at(3), 0);

    // other domains are left alone
    BOOST_CHECK(attributes.values<bool>("flat")->at(0));
}

BOOST_AUTO_TEST_CASE(attributes_validate_test) {
    Attributes attributes;
    BOOST_REQUIRE(attributes.add("color", Domain::Point, Type::Color, 4).has_value());
    BOOST_CHECK_EQUAL(reason(attributes.validate(only(Domain::Point, 4))), "");
    BOOST_CHECK_EQUAL(reason(attributes.validate(only(Domain::Point, 5))), "attribute color has 4 values for 5 points");

    // values that are not the alternative the type holds are found
    attributes.find("color")->values = std::vector<glm::vec3>(4, glm::vec3(1.0F));
    BOOST_CHECK_EQUAL(reason(attributes.validate(only(Domain::Point, 4))), "attribute color holds values of another type");
}

BOOST_AUTO_TEST_CASE(brep_parts_grow_attributes_test) {
    v3d::brep::BRep mesh;
    BOOST_REQUIRE(mesh.attributes().add("weight", Domain::Point, Type::Float, 0).has_value());
    BOOST_REQUIRE(mesh.attributes().add("crease", Domain::Edge, Type::Float, 0).has_value());
    BOOST_REQUIRE(mesh.attributes().add("uv", Domain::Corner, Type::Uv, 0).has_value());
    const v3d::brep::Index point = mesh.addVertex(v3d::brep::Vertex(glm::vec3(1.0F)));
    const v3d::brep::Index half = mesh.addEdge(v3d::brep::HalfEdge(point));

    // a half edge that names no numbered edge is given one, and every attribute grows with its part
    BOOST_CHECK_EQUAL(mesh.edge(half)->fullEdge(), 0U);
    BOOST_CHECK_EQUAL(mesh.fullEdgeCount(), 1U);
    BOOST_CHECK_EQUAL(mesh.attributes().find("weight")->size(), 1U);
    BOOST_CHECK_EQUAL(mesh.attributes().find("crease")->size(), 1U);
    BOOST_CHECK_EQUAL(mesh.attributes().find("uv")->size(), 1U);
    BOOST_CHECK_EQUAL(reason(mesh.validate()), "");

    // a mesh with a value missing fails validation
    mesh.attributes().values<glm::vec2>("uv")->pop_back();
    BOOST_CHECK_EQUAL(reason(mesh.validate()), "attribute uv has 0 values for 1 corners");
}

BOOST_AUTO_TEST_CASE(brep_snapshot_restores_attributes_test) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = v3d::brep::cube();
    BOOST_REQUIRE(mesh->attributes().add("sharp", Domain::Edge, Type::Bool, mesh->fullEdgeCount()).has_value());
    const v3d::brep::BRep::Snapshot before = mesh->snapshot();
    const Attributes kept = mesh->attributes();

    (*mesh->attributes().values<bool>("sharp"))[3] = true;
    (*mesh->attributes().values<glm::vec2>("uv"))[0] = glm::vec2(9.0F);
    BOOST_REQUIRE(mesh->attributes().add("color", Domain::Point, Type::Color, mesh->vertexCount()).has_value());
    mesh->addFullEdge();
    BOOST_CHECK(!(mesh->attributes() == kept));

    mesh->restore(before);
    BOOST_CHECK((mesh->attributes() == kept));
    BOOST_CHECK_EQUAL(mesh->fullEdgeCount(), before.fullEdges);
    BOOST_CHECK_EQUAL(reason(mesh->validateStrict()), "");
}

BOOST_AUTO_TEST_CASE(brep_edges_numbered_once_for_each_pair_test) {
    // a closed cube has twelve edges, each named by both of its half edges
    const boost::shared_ptr<v3d::brep::BRep> mesh = v3d::brep::cube();
    BOOST_CHECK_EQUAL(mesh->fullEdgeCount(), 12U);
    std::set<v3d::brep::Index> numbers;
    for (v3d::brep::Index half = 0; half < mesh->edgeCount(); half++) {
        const v3d::brep::HalfEdge* edge = mesh->edge(half);
        BOOST_CHECK_EQUAL(edge->fullEdge(), mesh->edge(edge->pair())->fullEdge());
        numbers.insert(edge->fullEdge());
    }
    BOOST_CHECK_EQUAL(numbers.size(), 12U);

    // numbering from the pairs alone gives the same numbers in half edge order, and resets the
    // values on edges
    BOOST_REQUIRE(mesh->attributes().add("crease", Domain::Edge, Type::Float, 12).has_value());
    (*mesh->attributes().values<float>("crease"))[0] = 2.0F;
    const v3d::brep::BRep::Snapshot built = mesh->snapshot();
    mesh->numberEdges();
    for (v3d::brep::Index half = 0; half < mesh->edgeCount(); half++) {
        BOOST_CHECK_EQUAL(mesh->edge(half)->fullEdge(), built.edges[half].fullEdge());
    }
    BOOST_CHECK_EQUAL(mesh->attributes().values<float>("crease")->at(0), 0.0F);
    BOOST_CHECK_EQUAL(reason(mesh->validateStrict()), "");
}

BOOST_AUTO_TEST_CASE(brep_validate_numbered_edges_test) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = v3d::brep::cube();
    const v3d::brep::Index pair = mesh->edge(0)->pair();
    const v3d::brep::Index other = mesh->edge(1)->fullEdge();

    // a pair whose halves name different edges is not sound, nor is an edge named three times
    mesh->edge(pair)->fullEdge(other);
    BOOST_CHECK(mesh->validate().has_value());
    BOOST_CHECK_EQUAL(reason(mesh->validateStrict()), "edge 0 and its pair " + std::to_string(pair) + " name different numbered edges");

    // a number past the last is a reference to nothing
    mesh->edge(0)->fullEdge(static_cast<v3d::brep::Index>(mesh->fullEdgeCount()));
    BOOST_CHECK_EQUAL(reason(mesh->validate()), "edge 0 names something the mesh does not hold");
}

BOOST_AUTO_TEST_CASE(brep_validate_edge_named_by_unpaired_halves_test) {
    // two half edges with no pair may not share a numbered edge
    v3d::brep::BRep mesh;
    const v3d::brep::Index point = mesh.addVertex(v3d::brep::Vertex(glm::vec3(0.0F)));
    const v3d::brep::Index first = mesh.addEdge(v3d::brep::HalfEdge(point));
    v3d::brep::HalfEdge second(point);
    second.fullEdge(mesh.edge(first)->fullEdge());
    mesh.addEdge(second);
    BOOST_CHECK_EQUAL(reason(mesh.validateStrict()), "numbered edge 0 is named by 2 half edges");
}

};  // namespace
