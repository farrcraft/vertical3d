/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Primitives.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/CatmullRom.h>
#include <api/curve/Curve.h>
#include <api/curve/Curves.h>
#include <api/curve/Nurbs.h>
#include <api/curve/Poly.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/store/Blob.h>
#include <vertical3d/src/store/Buffer.h>
#include <vertical3d/src/store/codec/Codec.h>
#include <vertical3d/src/store/Records.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

/**
 * An item's blobs as a document's row would hold them.
 **/
v3d::editor::store::codec::Blobs blobsOf(const v3d::editor::scene::item::Item& item) {
    v3d::editor::store::codec::Blobs blobs;
    for (const v3d::editor::store::Buffer& buffer : v3d::editor::store::codec::codecOf(item.kind()).buffers(item)) {
        blobs[buffer.role] = v3d::editor::store::Blob{ .count = static_cast<std::int64_t>(buffer.count), .data = buffer.data };
    }
    return blobs;
}

/**
 * The records a document would hold for an item: a mesh's geometry under id 1, and nothing for
 * any other kind.
 **/
v3d::editor::store::Records recordsOf(const v3d::editor::scene::item::Item& item) {
    v3d::editor::store::Records records;
    if (item.kind() == v3d::editor::scene::item::Item::Kind::Mesh) {
        records.geometry(1, static_cast<const v3d::editor::scene::item::Mesh&>(item).geometry());
    }
    return records;
}

/**
 * An item's payload as a document's row would hold it.
 **/
boost::json::object payloadOf(const v3d::editor::scene::item::Item& item) {
    return boost::json::parse(boost::json::serialize(v3d::editor::store::codec::codecOf(item.kind()).payload(item, recordsOf(item)))).as_object();
}

/**
 * Read a row of a kind at its codec's version, with no records.
 **/
v3d::editor::store::codec::Decoded readRow(v3d::editor::scene::item::Item::Kind kind, const boost::json::object& payload,
    const v3d::editor::store::codec::Blobs& blobs) {
    const v3d::editor::store::codec::Codec& codec = v3d::editor::store::codec::codecOf(kind);
    return codec.read(codec.version(), payload, blobs, v3d::editor::store::Records());
}

/**
 * Write an item through its kind's codec and read it back, as a document's row would hold it.
 **/
boost::shared_ptr<v3d::editor::scene::item::Item> roundTrip(const v3d::editor::scene::item::Item& item) {
    const v3d::editor::store::codec::Codec& codec = v3d::editor::store::codec::codecOf(item.kind());
    const v3d::editor::store::codec::Decoded read = codec.read(codec.version(), payloadOf(item), blobsOf(item), recordsOf(item));
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read.has_value() ? std::string() : read.error().reason));
    return *read;
}

/**
 * @return why a codec refused a row, or nothing when it read one
 **/
std::string refusal(const v3d::editor::store::codec::Decoded& read) {
    return read.has_value() ? std::string() : read.error().reason;
}

/**
 * An item holding one curve of each type: an open poly curve, a closed Catmull-Rom curve, a
 * Bezier curve with a handle of each type, and a weighted NURBS curve with knots of its own. It
 * renders, at a width and resolution away from the defaults.
 **/
boost::shared_ptr<v3d::editor::scene::item::Curve> everyCurve() {
    const boost::shared_ptr<v3d::curve::Curves> curves = boost::make_shared<v3d::curve::Curves>();
    curves->resolution(5);
    const std::vector<glm::vec3> points{ { 0, 0, 0 }, { 1, 2, 0 }, { 3, 1, 1 }, { 4, 4, 0 } };
    BOOST_REQUIRE(curves->add({ .shape = v3d::curve::Poly{ points } }).has_value());
    BOOST_REQUIRE(curves->add({ .shape = v3d::curve::CatmullRom{ points }, .closed = true }).has_value());

    v3d::curve::Bezier bezier;
    for (const glm::vec3& point : points) {
        bezier.points.push_back({ .position = point, .left = point - glm::vec3(0.5F, 0, 0), .right = point + glm::vec3(0, 0.5F, 0),
            .leftType = v3d::curve::Handle::Free, .rightType = v3d::curve::Handle::Free });
    }
    bezier.points[1].leftType = v3d::curve::Handle::Aligned;
    bezier.points[2].rightType = v3d::curve::Handle::Vector;
    bezier.points[3].leftType = v3d::curve::Handle::Automatic;
    BOOST_REQUIRE(curves->add({ .shape = bezier }).has_value());

    v3d::curve::Nurbs nurbs;
    nurbs.order = 3;
    nurbs.points = points;
    nurbs.weights = { 1.0F, 0.5F, 2.0F, 1.0F };
    nurbs.knots = { 0, 0, 0, 1.5F, 4, 4, 4 };
    BOOST_REQUIRE(curves->add({ .shape = nurbs }).has_value());

    const boost::shared_ptr<v3d::editor::scene::item::Curve> item = boost::make_shared<v3d::editor::scene::item::Curve>(curves);
    item->style({ .renders = true, .width = 0.125F });
    return item;
}

BOOST_AUTO_TEST_CASE(codec_every_kind_test) {
    // every kind has one codec, under a name no other has, and the name finds it again. The list
    // of every codec holds each kind's, in the order of the kinds
    std::set<std::string_view> names;
    const std::vector<const v3d::editor::store::codec::Codec*>& all = v3d::editor::store::codec::codecs();
    for (const v3d::editor::scene::item::Item::Kind kind : { v3d::editor::scene::item::Item::Kind::Mesh, v3d::editor::scene::item::Item::Kind::Camera,
        v3d::editor::scene::item::Item::Kind::Light, v3d::editor::scene::item::Item::Kind::Group, v3d::editor::scene::item::Item::Kind::Curve,
        v3d::editor::scene::item::Item::Kind::Joint, v3d::editor::scene::item::Item::Kind::Joint2D,
        v3d::editor::scene::item::Item::Kind::Figure, v3d::editor::scene::item::Item::Kind::Lattice }) {
        const v3d::editor::store::codec::Codec& codec = v3d::editor::store::codec::codecOf(kind);
        BOOST_CHECK(codec.kind() == kind);
        BOOST_CHECK(names.insert(codec.name()).second);
        BOOST_CHECK(v3d::editor::store::codec::codecNamed(codec.name()) == &codec);
        BOOST_CHECK_GT(codec.version(), 0);
        BOOST_REQUIRE_LT(names.size() - 1, all.size());
        BOOST_CHECK(all[names.size() - 1] == &codec);
    }
    BOOST_CHECK_EQUAL(all.size(), names.size());
    BOOST_CHECK(v3d::editor::store::codec::codecNamed("spline") == nullptr);

    // only a mesh and a curve have rows that hold blobs, a mesh's only at version 1
    BOOST_CHECK(v3d::editor::store::codec::codecOf(v3d::editor::scene::item::Item::Kind::Mesh).buffered());
    BOOST_CHECK(v3d::editor::store::codec::codecOf(v3d::editor::scene::item::Item::Kind::Mesh).buffers(v3d::editor::scene::item::Mesh(v3d::brep::cube())).empty());
    BOOST_CHECK(v3d::editor::store::codec::codecOf(v3d::editor::scene::item::Item::Kind::Curve).buffered());
    BOOST_CHECK(!v3d::editor::store::codec::codecOf(v3d::editor::scene::item::Item::Kind::Light).buffered());
}

BOOST_AUTO_TEST_CASE(codec_round_trip_test) {
    // each codec reads what it writes, and the item comes back as its kind
    v3d::editor::scene::item::Light light;
    light.emission({ .type = v3d::editor::scene::item::Light::Type::Spot, .colour = glm::vec3(0.5F, 0.25F, 1.0F), .intensity = 3.0F });
    const boost::shared_ptr<v3d::editor::scene::item::Light> lit = v3d::editor::scene::item::as<v3d::editor::scene::item::Light>(roundTrip(light));
    BOOST_REQUIRE(lit);
    BOOST_CHECK(lit->emission().type == v3d::editor::scene::item::Light::Type::Spot);
    BOOST_CHECK(lit->emission().colour == glm::vec3(0.5F, 0.25F, 1.0F));

    v3d::editor::scene::item::Camera camera;
    camera.lens({ .projection = v3d::editor::scene::item::Camera::Projection::Orthographic, .extent = 4.0F });
    const boost::shared_ptr<v3d::editor::scene::item::Camera> seen = v3d::editor::scene::item::as<v3d::editor::scene::item::Camera>(roundTrip(camera));
    BOOST_REQUIRE(seen);
    BOOST_CHECK(seen->lens().projection == v3d::editor::scene::item::Camera::Projection::Orthographic);
    BOOST_CHECK_EQUAL(seen->lens().extent, 4.0F);

    // a mesh refers to its geometry, and reads back showing the record it refers to
    const v3d::editor::scene::item::Mesh mesh(v3d::brep::cube());
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> shape = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(roundTrip(mesh));
    BOOST_REQUIRE(shape);
    BOOST_CHECK(shape->geometry() == mesh.geometry());
    BOOST_CHECK_EQUAL(payloadOf(mesh).at("geometry").to_number<std::int64_t>(), 1);

    BOOST_CHECK(v3d::editor::scene::item::as<v3d::editor::scene::item::Group>(roundTrip(v3d::editor::scene::item::Group())));
}

BOOST_AUTO_TEST_CASE(codec_stores_a_lens_and_an_emission_as_documented_test) {
    // a camera stores its field of view and extent as numbers and its clipping as two, and a
    // light its colour as three and its intensity, cone and delta as numbers
    v3d::editor::scene::item::Camera camera;
    camera.lens({ .fov = 40.0F, .extent = 3.0F, .clipping = glm::vec2(0.5F, 80.0F) });
    const boost::json::object lens = payloadOf(camera);
    BOOST_CHECK_EQUAL(lens.size(), 4U);
    BOOST_CHECK_EQUAL(lens.at("projection").as_string(), "perspective");
    BOOST_CHECK_EQUAL(lens.at("fov").to_number<double>(), 40.0);
    BOOST_CHECK_EQUAL(lens.at("extent").to_number<double>(), 3.0);
    BOOST_REQUIRE(lens.at("clipping").is_array());
    BOOST_REQUIRE_EQUAL(lens.at("clipping").as_array().size(), 2U);
    BOOST_CHECK_EQUAL(lens.at("clipping").as_array()[0].to_number<double>(), 0.5);
    BOOST_CHECK_EQUAL(lens.at("clipping").as_array()[1].to_number<double>(), 80.0);

    v3d::editor::scene::item::Light light;
    light.emission({ .type = v3d::editor::scene::item::Light::Type::Spot, .colour = glm::vec3(0.5F, 0.25F, 1.0F), .intensity = 3.0F, .cone = 0.5F,
        .delta = 0.125F });
    const boost::json::object emission = payloadOf(light);
    BOOST_CHECK_EQUAL(emission.size(), 5U);
    BOOST_CHECK_EQUAL(emission.at("type").as_string(), "spot");
    BOOST_REQUIRE(emission.at("colour").is_array());
    BOOST_REQUIRE_EQUAL(emission.at("colour").as_array().size(), 3U);
    BOOST_CHECK_EQUAL(emission.at("colour").as_array()[1].to_number<double>(), 0.25);
    BOOST_CHECK_EQUAL(emission.at("intensity").to_number<double>(), 3.0);
    BOOST_CHECK_EQUAL(emission.at("cone").to_number<double>(), 0.5);
    BOOST_CHECK_EQUAL(emission.at("delta").to_number<double>(), 0.125);

    // and a field that is not the number or the numbers it should be is refused
    boost::json::object clipped = lens;
    clipped["clipping"] = boost::json::array{ 0.5 };
    BOOST_CHECK_EQUAL(refusal(readRow(v3d::editor::scene::item::Item::Kind::Camera, clipped, {})),
        "a field of its lens is not a finite number");
}

BOOST_AUTO_TEST_CASE(codec_refuses_test) {
    // a payload with a field its version does not define is refused, and so is a mesh at version
    // 1 missing one of its blobs
    boost::json::object extra;
    extra["colour"] = 1.0;
    BOOST_CHECK_EQUAL(refusal(readRow(v3d::editor::scene::item::Item::Kind::Group, extra, {})),
        "its payload has a field its version does not define");
    const v3d::editor::store::codec::Codec& mesh = v3d::editor::store::codec::codecOf(v3d::editor::scene::item::Item::Kind::Mesh);
    BOOST_CHECK_EQUAL(refusal(mesh.read(1, boost::json::object(), {}, v3d::editor::store::Records())),
        "it does not have its vertices, edges and faces");

    // a mesh at its own version refers to a geometry the document holds, and holds no blobs
    boost::json::object refers;
    refers["geometry"] = 1;
    refers["materials"] = boost::json::object();
    BOOST_CHECK_EQUAL(refusal(readRow(v3d::editor::scene::item::Item::Kind::Mesh, refers, {})), "its geometry is not one the document holds");
    refers["geometry"] = "1";
    v3d::editor::store::Records records;
    records.geometry(1, v3d::brep::cube());
    BOOST_CHECK_EQUAL(refusal(mesh.read(mesh.version(), refers, {}, records)), "its geometry is not one the document holds");
    refers["geometry"] = 1;
    BOOST_CHECK(mesh.read(mesh.version(), refers, {}, records).has_value());
    v3d::editor::store::codec::Blobs blobs;
    blobs["vertices"] = v3d::editor::store::Blob{};
    BOOST_CHECK_EQUAL(refusal(mesh.read(mesh.version(), refers, blobs, records)), "it has blobs its version does not define");
    BOOST_CHECK_EQUAL(refusal(mesh.read(mesh.version(), boost::json::object(), {}, records)), "its payload has no geometry");
}

BOOST_AUTO_TEST_CASE(codec_curve_round_trip_test) {
    // every curve comes back as it was written, with its type, closure, handles, weights and
    // knots, and so do the style and the resolution
    const boost::shared_ptr<v3d::editor::scene::item::Curve> made = everyCurve();
    const v3d::editor::scene::item::Curve& written = *made;
    const boost::shared_ptr<v3d::editor::scene::item::Curve> read = v3d::editor::scene::item::as<v3d::editor::scene::item::Curve>(roundTrip(written));
    BOOST_REQUIRE(read);
    BOOST_CHECK(read->style() == written.style());
    BOOST_CHECK_EQUAL(read->geometry()->resolution(), 5U);
    BOOST_REQUIRE_EQUAL(read->geometry()->size(), written.geometry()->size());
    for (std::size_t index = 0; index < read->geometry()->size(); index++) {
        BOOST_CHECK_MESSAGE(read->geometry()->curve(index) == written.geometry()->curve(index), "curve " << index);
    }
}

BOOST_AUTO_TEST_CASE(codec_curve_refuses_test) {
    const boost::shared_ptr<v3d::editor::scene::item::Curve> made = everyCurve();
    const v3d::editor::scene::item::Curve& written = *made;

    // a points blob one point short of what the curves hold
    v3d::editor::store::codec::Blobs blobs = blobsOf(written);
    blobs["points"].count--;
    blobs["points"].data.resize(blobs["points"].data.size() - (3 * sizeof(float)));
    BOOST_CHECK_EQUAL(refusal(readRow(written.kind(), payloadOf(written), blobs)),
        "its points, handles, weights or knots are not as many as its curves hold");

    // a handle type past the last one
    blobs = blobsOf(written);
    blobs["handles"].data[0] = std::byte{ 4 };
    BOOST_CHECK_EQUAL(refusal(readRow(written.kind(), payloadOf(written), blobs)), "a Bezier handle's type is not one a handle can have");

    // knots that fall, which a curve cannot be evaluated with
    blobs = blobsOf(written);
    const float falling = -1.0F;
    std::memcpy(blobs["knots"].data.data() + (3 * sizeof(float)), &falling, sizeof(float));
    BOOST_CHECK(refusal(readRow(written.kind(), payloadOf(written), blobs)).starts_with("a curve cannot be drawn: "));

    // a width of nothing, and a resolution of nothing
    boost::json::object payload = payloadOf(written);
    payload["width"] = 0.0;
    BOOST_CHECK_EQUAL(refusal(readRow(written.kind(), payload, blobsOf(written))), "its width is not above zero");
    payload = payloadOf(written);
    payload["resolution"] = 0;
    BOOST_CHECK_EQUAL(refusal(readRow(written.kind(), payload, blobsOf(written))), "its resolution is not a whole number from 1 to 1024");

    // a missing blob
    blobs = blobsOf(written);
    blobs.erase("weights");
    BOOST_CHECK_EQUAL(refusal(readRow(written.kind(), payloadOf(written), blobs)),
        "it does not have exactly its curves, points, handles, weights and knots");
}

};  // namespace
