/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Bindings.h"

#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/wrap/Binding.h>
#include <vertical3d/src/store/Blob.h>
#include <vertical3d/src/store/Buffer.h>
#include <vertical3d/src/store/Bytes.h>
#include <vertical3d/src/store/codec/Codec.h>
#include <vertical3d/src/store/Cursor.h>
#include <vertical3d/src/store/Payload.h>

#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::store::internal {

namespace {

using scene::deform::wrap::Binding;

constexpr const char* REST = "rest";
constexpr const char* PLACES = "places";

/**
 * The size of one entry of each blob. A vertex is three floats, and a place three 32 bit numbers
 * and three floats.
 **/
constexpr std::size_t REST_SIZE = 3 * sizeof(float);
constexpr std::size_t PLACE_SIZE = (3 * sizeof(v3d::brep::Index)) + (3 * sizeof(float));

/**
 * A numbering, which is kept as 16 hexadecimal digits because a JSON number cannot hold them all.
 **/
std::optional<std::uint64_t> numbering(const boost::json::value& value) {
    constexpr std::size_t DIGITS = 16;
    const std::string text(word(value));
    std::uint64_t read = 0;
    const char* const end = text.data() + text.size();
    const std::from_chars_result done = std::from_chars(text.data(), end, read, 16);
    if (text.size() != DIGITS || done.ec != std::errc() || done.ptr != end) {
        return std::nullopt;
    }
    return read;
}

/**
 * Read the vertices of the surface and the places on it.
 **/
std::expected<void, v3d::type::Failure> readBlobs(const Blob& rest, const Blob& places, Binding* binding) {
    if (auto filled = sized(rest, REST_SIZE, REST); !filled) {
        return filled;
    }
    if (auto filled = sized(places, PLACE_SIZE, PLACES); !filled) {
        return filled;
    }
    Cursor vertices(rest.data);
    for (std::int64_t entry = 0; entry < rest.count; entry++) {
        binding->rest.push_back(vertices.vector());
        if (!finite(binding->rest.back())) {
            return v3d::type::fail("a vertex of its rest is not finite");
        }
    }
    Cursor cursor(places.data);
    for (std::int64_t entry = 0; entry < places.count; entry++) {
        Binding::Place& place = binding->places.emplace_back();
        for (v3d::brep::Index& corner : place.corners) {
            corner = cursor.next<v3d::brep::Index>();
            if (corner >= binding->rest.size()) {
                return v3d::type::fail("one of its places is on a vertex its rest does not have");
            }
        }
        for (float& share : place.shares) {
            share = cursor.next<float>();
            if (!std::isfinite(share) || share < 0.0F || share > 1.0F) {
                return v3d::type::fail("a share of one of its places is not from 0 to 1");
            }
        }
    }
    return {};
}

};  // namespace

/**
 **/
boost::json::value encoded(const Bound& binding) {
    if (!binding) {
        return nullptr;
    }
    return boost::json::object{ { "mesh", std::format("{:016x}", binding->mesh) }, { "surface", std::format("{:016x}", binding->surface) },
        { "mirrored", binding->mirrored } };
}

/**
 **/
std::vector<Buffer> blobsOf(const Bound& binding) {
    if (!binding) {
        return {};
    }
    Buffer rest{ .role = REST, .count = binding->rest.size() };
    for (const glm::vec3& vertex : binding->rest) {
        put(&rest.data, vertex);
    }
    Buffer places{ .role = PLACES, .count = binding->places.size() };
    for (const Binding::Place& place : binding->places) {
        for (const v3d::brep::Index corner : place.corners) {
            put(&places.data, corner);
        }
        for (const float share : place.shares) {
            put(&places.data, share);
        }
    }
    return { std::move(rest), std::move(places) };
}

/**
 **/
std::expected<Bound, v3d::type::Failure> readBinding(const boost::json::value& payload, const codec::Blobs& blobs) {
    if (payload.is_null()) {
        return blobs.empty() ? std::expected<Bound, v3d::type::Failure>() : v3d::type::fail("it has blobs and is not bound");
    }
    if (!payload.is_object()) {
        return v3d::type::fail("its binding is not an object");
    }
    const boost::json::object& fields = payload.as_object();
    if (auto held = exactly(fields, { "mesh", "surface", "mirrored" }); !held) {
        return std::unexpected(std::move(held.error()));
    }
    const std::optional<std::uint64_t> mesh = numbering(fields.at("mesh"));
    const std::optional<std::uint64_t> surface = numbering(fields.at("surface"));
    if (!mesh || !surface || !fields.at("mirrored").is_bool()) {
        return v3d::type::fail("its binding is not two numberings of 16 hexadecimal digits and a boolean");
    }
    if (blobs.size() != 2 || !blobs.contains(REST) || !blobs.contains(PLACES)) {
        return v3d::type::fail("its blobs are not a rest and its places");
    }
    const boost::shared_ptr<Binding> made = boost::make_shared<Binding>();
    made->mesh = *mesh;
    made->surface = *surface;
    made->mirrored = fields.at("mirrored").as_bool();
    return readBlobs(blobs.at(REST), blobs.at(PLACES), made.get()).transform([&made]() -> Bound { return made; });
}

};  // namespace v3d::editor::store::internal
