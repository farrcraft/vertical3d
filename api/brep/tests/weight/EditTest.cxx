/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Influence.h>

#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "Weighted.h"

#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace weight = v3d::brep::weight;

using v3d::brep::Attributes;
using v3d::brep::BRep;
using weight::Influences;
using weight::tests::graded;
using weight::tests::holds;
using weight::tests::refusal;
using weight::tests::strip;

const std::vector<v3d::brep::Index> NONE;

constexpr float NOT_A_NUMBER = std::numeric_limits<float>::quiet_NaN();

/**
 * Every vertex of the strip.
 **/
std::vector<v3d::brep::Index> every() {
    return { 0, 1, 2, 3, 4, 5 };
}

BOOST_AUTO_TEST_CASE(weights_set_test) {
    BRep mesh;
    strip(&mesh, graded());
    BOOST_CHECK(weight::set(mesh, { 0, 3 }, 1, 0.25F, NONE).value_or(false));

    // a point enters the group or has its weight there replaced, and its other weights stay
    BOOST_CHECK(holds(mesh, 0, { { 0, 1.0F }, { 1, 0.25F } }));
    BOOST_CHECK(holds(mesh, 3, { { 0, 0.5F }, { 1, 0.25F } }));
    BOOST_CHECK(holds(mesh, 2, graded()[2]));
    BOOST_CHECK_EQUAL(weight::weightOf(mesh, 0, 1), 0.25F);
    BOOST_CHECK_EQUAL(weight::weightOf(mesh, 0, 2), 0.0F);
    BOOST_CHECK_EQUAL(weight::weightOf(mesh, 9, 0), 0.0F);

    // 0 takes a point out, and a weight past 1 is held at it
    BOOST_CHECK(weight::set(mesh, { 0 }, 0, 0.0F, NONE).value_or(false));
    BOOST_CHECK(holds(mesh, 0, { { 1, 0.25F } }));
    BOOST_CHECK(weight::set(mesh, { 5 }, 0, 7.0F, NONE).value_or(false));
    BOOST_CHECK(holds(mesh, 5, { { 0, 1.0F }, { 2, 1.0F } }));
    BOOST_CHECK_EQUAL(refusal(mesh.validate()), "");

    // a weight a point has already changes nothing, and is not counted
    const std::uint64_t changes = mesh.changes();
    BOOST_CHECK(!weight::set(mesh, { 0 }, 1, 0.25F, NONE).value_or(true));
    BOOST_CHECK_EQUAL(mesh.changes(), changes);
}

BOOST_AUTO_TEST_CASE(weights_attribute_is_made_when_needed_test) {
    BRep mesh;
    strip(&mesh, graded());
    mesh.attributes().remove(Attributes::WEIGHTS);
    BOOST_CHECK(!weight::set(mesh, every(), 1, 0.0F, NONE).value_or(true));
    BOOST_CHECK(!weight::normalize(mesh, every(), NONE).value_or(true));
    BOOST_CHECK(!weight::smooth(mesh, every(), std::nullopt, 1.0F, NONE).value_or(true));
    BOOST_CHECK(mesh.attributes().find(Attributes::WEIGHTS) == nullptr);

    BOOST_CHECK(weight::set(mesh, { 4 }, 1, 0.5F, NONE).value_or(false));
    BOOST_CHECK(holds(mesh, 0, {}));
    BOOST_CHECK(holds(mesh, 4, { { 1, 0.5F } }));
    BOOST_CHECK_EQUAL(refusal(mesh.validate()), "");
}

BOOST_AUTO_TEST_CASE(weights_add_and_scale_test) {
    BRep mesh;
    strip(&mesh, graded());
    BOOST_CHECK(weight::add(mesh, { 0, 2, 3 }, 1, 0.25F, NONE).value_or(false));
    BOOST_CHECK(holds(mesh, 0, { { 0, 1.0F }, { 1, 0.25F } }));
    BOOST_CHECK(holds(mesh, 3, { { 0, 0.5F }, { 1, 0.75F } }));

    // a point whose weight falls to 0 or below leaves the group
    BOOST_CHECK(weight::add(mesh, { 0, 2, 3, 5 }, 1, -0.5F, NONE).value_or(false));
    BOOST_CHECK(holds(mesh, 0, { { 0, 1.0F } }));
    BOOST_CHECK(holds(mesh, 2, { { 0, 0.75F } }));
    BOOST_CHECK(holds(mesh, 3, { { 0, 0.5F }, { 1, 0.25F } }));
    BOOST_CHECK(holds(mesh, 5, { { 2, 1.0F } }));

    // scaling puts no new point in the group, and holds a weight at 1
    BOOST_CHECK(weight::scale(mesh, { 0, 3 }, 1, 2.0F, NONE).value_or(false));
    BOOST_CHECK(holds(mesh, 0, { { 0, 1.0F } }));
    BOOST_CHECK(holds(mesh, 3, { { 0, 0.5F }, { 1, 0.5F } }));
    BOOST_CHECK(weight::scale(mesh, { 3 }, 1, 8.0F, NONE).value_or(false));
    BOOST_CHECK(holds(mesh, 3, { { 0, 0.5F }, { 1, 1.0F } }));
    BOOST_CHECK(weight::scale(mesh, { 3 }, 1, 0.0F, NONE).value_or(false));
    BOOST_CHECK(holds(mesh, 3, { { 0, 0.5F } }));
}

BOOST_AUTO_TEST_CASE(weights_normalize_test) {
    BRep mesh;
    strip(&mesh, { { { 0, 0.25F }, { 1, 0.25F } }, { { 0, 0.5F }, { 1, 0.75F }, { 2, 0.25F } }, { { 0, 1.0F }, { 2, 0.5F } }, {}, { { 0, 0.5F } },
        { { 1, 0.5F }, { 2, 0.5F } } });

    // the unlocked groups share what the locked ones leave, in the proportions they had
    BOOST_CHECK(weight::normalize(mesh, every(), { 0 }).value_or(false));
    BOOST_CHECK(holds(mesh, 0, { { 0, 0.25F }, { 1, 0.75F } }));
    BOOST_CHECK(holds(mesh, 1, { { 0, 0.5F }, { 1, 0.375F }, { 2, 0.125F } }));

    // locked weights that fill the point leave its other groups nothing
    BOOST_CHECK(holds(mesh, 2, { { 0, 1.0F } }));

    // a point in no unlocked group stays as it is
    BOOST_CHECK(holds(mesh, 3, {}));
    BOOST_CHECK(holds(mesh, 4, { { 0, 0.5F } }));
    BOOST_CHECK(holds(mesh, 5, { { 1, 0.5F }, { 2, 0.5F } }));

    // with nothing locked every weight is divided by the sum, and a second call changes nothing
    BOOST_CHECK(weight::normalize(mesh, every(), NONE).value_or(false));
    BOOST_CHECK(holds(mesh, 4, { { 0, 1.0F } }));
    BOOST_CHECK(!weight::normalize(mesh, every(), NONE).value_or(true));
}

BOOST_AUTO_TEST_CASE(weights_set_then_normalize_test) {
    // the other groups give up what one group gains, when it is locked as the sum is restored
    BRep mesh;
    strip(&mesh, graded());
    BOOST_CHECK(weight::set(mesh, { 4 }, 0, 0.5F, NONE).value_or(false));
    BOOST_CHECK(weight::normalize(mesh, { 4 }, { 0 }).value_or(false));
    BOOST_CHECK(holds(mesh, 4, { { 0, 0.5F }, { 1, 0.25F }, { 2, 0.25F } }));
}

BOOST_AUTO_TEST_CASE(weights_limit_test) {
    const Influences three{ { 0, 0.2F }, { 1, 0.5F }, { 2, 0.3F } };
    BRep mesh;
    strip(&mesh, { three, three, three, {}, {}, {} });
    BOOST_CHECK(weight::limit(mesh, { 0 }, 2, NONE).value_or(false));
    BOOST_CHECK(holds(mesh, 0, { { 1, 0.5F }, { 2, 0.3F } }));

    // a locked group stays and counts, and more of them than the limit all stay
    BOOST_CHECK(weight::limit(mesh, { 1 }, 2, { 0 }).value_or(false));
    BOOST_CHECK(holds(mesh, 1, { { 0, 0.2F }, { 1, 0.5F } }));
    BOOST_CHECK(weight::limit(mesh, { 2 }, 1, { 0, 2 }).value_or(false));
    BOOST_CHECK(holds(mesh, 2, { { 0, 0.2F }, { 2, 0.3F } }));
    BOOST_CHECK(!weight::limit(mesh, every(), 3, NONE).value_or(true));
    BOOST_CHECK_EQUAL(refusal(weight::limit(mesh, every(), 0, NONE)), "a point keeps at least one influence");
}

BOOST_AUTO_TEST_CASE(weights_prune_test) {
    BRep mesh;
    strip(&mesh, graded());
    BOOST_CHECK(!weight::prune(mesh, every(), 0.25F, NONE).value_or(true));

    // a weight at the limit stays, and so does one in a locked group
    BOOST_CHECK(!weight::prune(mesh, every(), 0.5F, { 1 }).value_or(true));
    BOOST_CHECK(weight::prune(mesh, every(), 0.6F, { 1 }).value_or(false));
    BOOST_CHECK(holds(mesh, 2, { { 0, 0.75F }, { 1, 0.25F } }));
    BOOST_CHECK(holds(mesh, 3, { { 1, 0.5F } }));
    BOOST_CHECK(holds(mesh, 4, { { 1, 0.5F } }));

    // a point below the limit everywhere is left in no group
    BOOST_CHECK(weight::prune(mesh, every(), 0.6F, NONE).value_or(false));
    BOOST_CHECK(holds(mesh, 2, { { 0, 0.75F } }));
    BOOST_CHECK(holds(mesh, 3, {}));
}

BOOST_AUTO_TEST_CASE(weights_smooth_test) {
    // vertex 3 is joined to 0, 2 and 5, vertex 5 to 3 and 4, and vertex 0 to 1 and 3
    BRep mesh;
    strip(&mesh, { { { 0, 1.0F } }, { { 0, 1.0F } }, { { 0, 1.0F } }, { { 1, 1.0F } }, { { 2, 1.0F } }, { { 2, 1.0F } } });
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();
    BOOST_CHECK(weight::smooth(mesh, { 3, 0 }, std::nullopt, 0.5F, NONE).value_or(false));
    BOOST_CHECK(holds(mesh, 3, { { 0, 1.0F / 3.0F }, { 1, 0.5F }, { 2, 1.0F / 6.0F } }));

    // vertex 0 takes the weights vertex 3 had before, though vertex 3 was given first
    BOOST_CHECK(holds(mesh, 0, { { 0, 0.75F }, { 1, 0.25F } }));
    BOOST_CHECK(holds(mesh, 5, { { 2, 1.0F } }));
    BOOST_CHECK_EQUAL(refusal(mesh.validate()), "");

    // one group is smoothed alone, and a locked group stays
    mesh.restore(before);
    BOOST_CHECK(weight::smooth(mesh, { 3 }, 0, 0.5F, NONE).value_or(false));
    BOOST_CHECK(holds(mesh, 3, { { 0, 1.0F / 3.0F }, { 1, 1.0F } }));
    mesh.restore(before);
    BOOST_CHECK(weight::smooth(mesh, { 3 }, std::nullopt, 1.0F, { 0 }).value_or(false));
    BOOST_CHECK(holds(mesh, 3, { { 2, 1.0F / 3.0F } }));

    // no strength changes nothing, and neither does a point with no edge
    mesh.restore(before);
    BOOST_CHECK(!weight::smooth(mesh, every(), std::nullopt, 0.0F, NONE).value_or(true));
    const v3d::brep::Index loose = mesh.addVertex(v3d::brep::Vertex(glm::vec3(5.0F)));
    BOOST_CHECK(weight::set(mesh, { loose }, 0, 1.0F, NONE).value_or(false));
    BOOST_CHECK(!weight::smooth(mesh, { loose }, std::nullopt, 1.0F, NONE).value_or(true));
}

BOOST_AUTO_TEST_CASE(weights_refusals_test) {
    BRep mesh;
    strip(&mesh, graded());
    const Attributes before = mesh.attributes();
    BOOST_CHECK_EQUAL(refusal(weight::set(mesh, { 6 }, 0, 1.0F, NONE)), "the mesh has no vertex 6");
    BOOST_CHECK_EQUAL(refusal(weight::set(mesh, { 0 }, 3, 1.0F, NONE)), "the mesh has no weight group 3");
    BOOST_CHECK_EQUAL(refusal(weight::set(mesh, { 0 }, 1, 1.0F, { 3 })), "the mesh has no weight group 3");
    BOOST_CHECK_EQUAL(refusal(weight::set(mesh, { 0 }, 1, 1.0F, { 1 })), "weight group hand is locked");
    BOOST_CHECK_EQUAL(refusal(weight::set(mesh, { 0 }, 1, NOT_A_NUMBER, NONE)), "a weight has to be a number");
    BOOST_CHECK_EQUAL(refusal(weight::add(mesh, { 0 }, 1, NOT_A_NUMBER, NONE)), "a weight has to be a number");
    BOOST_CHECK_EQUAL(refusal(weight::prune(mesh, { 0 }, NOT_A_NUMBER, NONE)), "a weight has to be a number");
    BOOST_CHECK_EQUAL(refusal(weight::scale(mesh, { 0 }, 1, -1.0F, NONE)), "weights are scaled by a number that is not negative");
    BOOST_CHECK_EQUAL(refusal(weight::smooth(mesh, { 0 }, 1, 1.5F, NONE)), "weights are smoothed by a strength from 0 to 1");
    BOOST_CHECK_EQUAL(refusal(weight::smooth(mesh, { 0 }, 1, 0.5F, { 1 })), "weight group hand is locked");
    BOOST_CHECK((mesh.attributes() == before));

    mesh.attributes().remove(Attributes::WEIGHTS);
    BOOST_REQUIRE(mesh.attributes().add(Attributes::WEIGHTS, v3d::brep::Domain::Point, v3d::brep::Type::Float, mesh.vertexCount()).has_value());
    BOOST_CHECK_EQUAL(refusal(weight::normalize(mesh, { 0 }, NONE)), "the mesh's weights attribute is of another type");
}

};  // namespace
