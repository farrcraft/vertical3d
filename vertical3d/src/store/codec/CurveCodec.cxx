/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "CurveCodec.h"

#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/CatmullRom.h>
#include <api/curve/Curve.h>
#include <api/curve/Curves.h>
#include <api/curve/Nurbs.h>
#include <api/curve/Poly.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/store/Blob.h>
#include <vertical3d/src/store/Buffer.h>
#include <vertical3d/src/store/Bytes.h>
#include <vertical3d/src/store/Cursor.h>
#include <vertical3d/src/store/Payload.h>
#include <vertical3d/src/store/Records.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <utility>
#include <type_traits>
#include <variant>
#include <vector>

#include "Codec.h"

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::store::codec {

/**
 **/
void CurveCodec::put(std::vector<std::byte>* bytes, const Record& record) {
    v3d::editor::store::put(bytes, static_cast<std::uint32_t>(record.type));
    v3d::editor::store::put(bytes, static_cast<std::uint32_t>(record.closed ? 1 : 0));
    v3d::editor::store::put(bytes, static_cast<std::uint32_t>(record.weighted ? 1 : 0));
    v3d::editor::store::put(bytes, record.order);
    v3d::editor::store::put(bytes, record.points);
    v3d::editor::store::put(bytes, record.knots);
}

/**
 **/
std::expected<std::vector<CurveCodec::Record>, v3d::type::Failure> CurveCodec::records(const Blob& blob) {
    std::vector<Record> read;
    Cursor cursor(blob.data);
    for (std::int64_t entry = 0; entry < blob.count; entry++) {
        const auto type = cursor.next<std::uint32_t>();
        const auto closed = cursor.next<std::uint32_t>();
        const auto weighted = cursor.next<std::uint32_t>();
        if (type > static_cast<std::uint32_t>(Type::Nurbs) || closed > 1 || weighted > 1) {
            return v3d::type::fail("a curve's type, closure or weighting is not one a curve can have");
        }
        const Record record{ .type = static_cast<Type>(type), .closed = closed == 1, .weighted = weighted == 1,
            .order = cursor.next<std::uint32_t>(), .points = cursor.next<std::uint32_t>(), .knots = cursor.next<std::uint32_t>() };
        if (record.type != Type::Nurbs && (record.weighted || record.order != 0 || record.knots != 0)) {
            return v3d::type::fail("a curve that is not NURBS has an order, weights or knots");
        }
        read.push_back(record);
    }
    return read;
}

/**
 **/
CurveCodec::Totals CurveCodec::totals(const std::vector<Record>& read) {
    Totals needed;
    for (const Record& record : read) {
        needed.points += record.type == Type::Bezier ? 3ULL * record.points : record.points;
        needed.handles += record.type == Type::Bezier ? record.points : 0;
        needed.weights += record.weighted ? record.points : 0;
        needed.knots += record.knots;
    }
    return needed;
}

/**
 **/
std::vector<float> CurveCodec::floats(Cursor* cursor, std::uint32_t count) {
    std::vector<float> read;
    read.reserve(count);
    for (std::uint32_t each = 0; each < count; each++) {
        read.push_back(cursor->next<float>());
    }
    return read;
}

/**
 **/
std::vector<glm::vec3> CurveCodec::vectors(Cursor* cursor, std::uint32_t count) {
    std::vector<glm::vec3> read;
    read.reserve(count);
    for (std::uint32_t each = 0; each < count; each++) {
        read.push_back(cursor->vector());
    }
    return read;
}

/**
 **/
std::expected<v3d::curve::Curve, v3d::type::Failure> CurveCodec::make(const Record& record, Cursors* from) {
    v3d::curve::Curve curve;
    curve.closed = record.closed;
    switch (record.type) {
        case Type::Poly:
            curve.shape = v3d::curve::Poly{ vectors(&from->points, record.points) };
            break;
        case Type::CatmullRom:
            curve.shape = v3d::curve::CatmullRom{ vectors(&from->points, record.points) };
            break;
        case Type::Bezier: {
            v3d::curve::Bezier bezier;
            for (std::uint32_t each = 0; each < record.points; each++) {
                v3d::curve::BezierPoint point;
                point.position = from->points.vector();
                point.left = from->points.vector();
                point.right = from->points.vector();
                const auto left = from->handles.next<std::uint8_t>();
                const auto right = from->handles.next<std::uint8_t>();
                if (left > static_cast<std::uint8_t>(v3d::curve::Handle::Automatic) ||
                    right > static_cast<std::uint8_t>(v3d::curve::Handle::Automatic)) {
                    return v3d::type::fail("a Bezier handle's type is not one a handle can have");
                }
                point.leftType = static_cast<v3d::curve::Handle>(left);
                point.rightType = static_cast<v3d::curve::Handle>(right);
                bezier.points.push_back(point);
            }
            curve.shape = bezier;
            break;
        }
        case Type::Nurbs: {
            v3d::curve::Nurbs nurbs;
            nurbs.order = record.order;
            nurbs.points = vectors(&from->points, record.points);
            if (record.weighted) {
                nurbs.weights = floats(&from->weights, record.points);
            }
            nurbs.knots = floats(&from->knots, record.knots);
            curve.shape = nurbs;
            break;
        }
    }
    return curve;
}

/**
 **/
std::expected<void, v3d::type::Failure> CurveCodec::decode(const Blobs& blobs, v3d::curve::Curves* curves) {
    if (blobs.size() != BLOBS || !blobs.contains("curves") || !blobs.contains("points") || !blobs.contains("handles") ||
        !blobs.contains("weights") || !blobs.contains("knots")) {
        return v3d::type::fail("it does not have exactly its curves, points, handles, weights and knots");
    }
    const Blob& curveBlob = blobs.at("curves");
    const Blob& pointBlob = blobs.at("points");
    const Blob& handleBlob = blobs.at("handles");
    const Blob& weightBlob = blobs.at("weights");
    const Blob& knotBlob = blobs.at("knots");
    const std::expected<void, v3d::type::Failure> fits = sized(curveBlob, CURVE_SIZE, "curves")
        .and_then([&]() { return sized(pointBlob, POINT_SIZE, "points"); })
        .and_then([&]() { return sized(handleBlob, HANDLE_SIZE, "handles"); })
        .and_then([&]() { return sized(weightBlob, NUMBER_SIZE, "weights"); })
        .and_then([&]() { return sized(knotBlob, NUMBER_SIZE, "knots"); });
    if (!fits) {
        return fits;
    }

    const std::expected<std::vector<Record>, v3d::type::Failure> read = records(curveBlob);
    if (!read) {
        return std::unexpected(read.error());
    }
    // every count is checked before anything is read, so no cursor reads past its blob
    const Totals needed = totals(*read);
    if (needed.points != static_cast<std::uint64_t>(pointBlob.count) ||
        needed.handles != static_cast<std::uint64_t>(handleBlob.count) ||
        needed.weights != static_cast<std::uint64_t>(weightBlob.count) || needed.knots != static_cast<std::uint64_t>(knotBlob.count)) {
        return v3d::type::fail("its points, handles, weights or knots are not as many as its curves hold");
    }

    Cursors from{ .points = Cursor(pointBlob.data), .handles = Cursor(handleBlob.data), .weights = Cursor(weightBlob.data),
        .knots = Cursor(knotBlob.data) };
    for (const Record& record : *read) {
        const std::expected<v3d::curve::Curve, v3d::type::Failure> curve = make(record, &from);
        if (!curve) {
            return std::unexpected(curve.error());
        }
        const auto added = curves->add(*curve);
        if (!added) {
            return v3d::type::fail("a curve cannot be drawn: " + added.error().reason);
        }
    }
    return {};
}

/**
 **/
scene::item::Item::Kind CurveCodec::kind() const noexcept {
    return scene::item::Item::Kind::Curve;
}

/**
 **/
std::string_view CurveCodec::name() const noexcept {
    return "curve";
}

/**
 **/
std::int64_t CurveCodec::version() const noexcept {
    return VERSION;
}

/**
 **/
bool CurveCodec::buffered() const noexcept {
    return true;
}

/**
 **/
boost::json::object CurveCodec::payload(const scene::item::Item& item, const Records& /*records*/) const {
    const scene::item::Curve& curve = static_cast<const scene::item::Curve&>(item);
    boost::json::object payload;
    payload["renders"] = curve.style().renders;
    payload["width"] = curve.style().width;
    payload["resolution"] = curve.geometry()->resolution();
    return payload;
}

/**
 **/
std::vector<Buffer> CurveCodec::buffers(const scene::item::Item& item) const {
    const v3d::curve::Curves& curves = *static_cast<const scene::item::Curve&>(item).geometry();
    Buffer records{ .role = "curves", .count = curves.size() };
    Buffer points{ .role = "points" };
    Buffer handles{ .role = "handles" };
    Buffer weights{ .role = "weights" };
    Buffer knots{ .role = "knots" };
    auto vectors = [&points](const std::vector<glm::vec3>& from) {
        for (const glm::vec3& point : from) {
            v3d::editor::store::put(&points.data, point);
        }
        points.count += from.size();
    };
    for (std::size_t index = 0; index < curves.size(); index++) {
        const v3d::curve::Curve& curve = curves.curve(index);
        Record record{ .closed = curve.closed };
        std::visit(
            [&](const auto& shape) {
                using Shape = std::decay_t<decltype(shape)>;
                record.points = static_cast<std::uint32_t>(shape.points.size());
                if constexpr (std::is_same_v<Shape, v3d::curve::Poly>) {
                    record.type = Type::Poly;
                    vectors(shape.points);
                } else if constexpr (std::is_same_v<Shape, v3d::curve::CatmullRom>) {
                    record.type = Type::CatmullRom;
                    vectors(shape.points);
                } else if constexpr (std::is_same_v<Shape, v3d::curve::Bezier>) {
                    record.type = Type::Bezier;
                    for (const v3d::curve::BezierPoint& point : shape.points) {
                        vectors({ point.position, point.left, point.right });
                        v3d::editor::store::put(&handles.data, static_cast<std::uint8_t>(point.leftType));
                        v3d::editor::store::put(&handles.data, static_cast<std::uint8_t>(point.rightType));
                        handles.count++;
                    }
                } else {
                    record.type = Type::Nurbs;
                    record.weighted = !shape.weights.empty();
                    record.order = shape.order;
                    record.knots = static_cast<std::uint32_t>(shape.knots.size());
                    vectors(shape.points);
                    for (const float weight : shape.weights) {
                        v3d::editor::store::put(&weights.data, weight);
                    }
                    weights.count += shape.weights.size();
                    for (const float knot : shape.knots) {
                        v3d::editor::store::put(&knots.data, knot);
                    }
                    knots.count += shape.knots.size();
                }
            },
            curve.shape);
        put(&records.data, record);
    }
    return { records, points, handles, weights, knots };
}

/**
 **/
Decoded CurveCodec::read(std::int64_t /*version*/, const boost::json::object& payload, const Blobs& blobs,
    const Records& /*records*/) const {
    if (auto fields = exactly(payload, { "renders", "width", "resolution" }); !fields) {
        return std::unexpected(std::move(fields.error()));
    }
    scene::item::Curve::Style style;
    float resolution = 0.0F;
    if (!payload.at("renders").is_bool() || !numbers(payload.at("width"), 1, &style.width) ||
        !numbers(payload.at("resolution"), 1, &resolution)) {
        return v3d::type::fail("its style is not a boolean and a finite width, or its resolution is not a number");
    }
    style.renders = payload.at("renders").get_bool();
    if (!style.valid()) {
        return v3d::type::fail("its width is not above zero");
    }
    if (resolution < 1.0F || resolution > MOST_PIECES || std::trunc(resolution) != resolution) {
        return v3d::type::fail("its resolution is not a whole number from 1 to 1024");
    }

    const boost::shared_ptr<v3d::curve::Curves> geometry = boost::make_shared<v3d::curve::Curves>();
    geometry->resolution(static_cast<unsigned int>(resolution));
    if (auto decoded = decode(blobs, geometry.get()); !decoded) {
        return std::unexpected(std::move(decoded.error()));
    }
    boost::shared_ptr<scene::item::Curve> curve = boost::make_shared<scene::item::Curve>(geometry);
    curve->style(style);
    return curve;
}

};  // namespace v3d::editor::store::codec
