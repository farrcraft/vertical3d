/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "LatticeCodec.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/store/Payload.h>
#include <vertical3d/src/store/Records.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Codec.h"

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::store::codec {

namespace {

/**
 * The counts a payload holds, or nothing when they are not ones a lattice can have.
 **/
std::optional<scene::item::lattice::Counts> countsIn(const boost::json::value& value) {
    scene::item::lattice::Counts counts{};
    if (!value.is_array() || value.as_array().size() != counts.size()) {
        return std::nullopt;
    }
    for (std::size_t axis = 0; axis < counts.size(); axis++) {
        const std::int64_t* const count = value.as_array()[axis].if_int64();
        if (count == nullptr || *count < scene::item::lattice::Cage::LEAST || *count > scene::item::lattice::Cage::MOST) {
            return std::nullopt;
        }
        counts[axis] = static_cast<int>(*count);
    }
    return counts;
}

};  // namespace

/**
 **/
scene::item::Item::Kind LatticeCodec::kind() const noexcept {
    return scene::item::Item::Kind::Lattice;
}

/**
 **/
std::string_view LatticeCodec::name() const noexcept {
    return "lattice";
}

/**
 **/
std::int64_t LatticeCodec::version() const noexcept {
    return VERSION;
}

/**
 **/
boost::json::object LatticeCodec::payload(const scene::item::Item& item, const Records& /*records*/) const {
    const scene::item::lattice::Cage& cage = static_cast<const scene::item::lattice::Lattice&>(item).cage();
    boost::json::array counts;
    for (const int count : cage.counts()) {
        counts.push_back(count);
    }
    boost::json::array offsets;
    offsets.reserve(cage.size() * 3);
    for (std::size_t point = 0; point < cage.size(); point++) {
        for (int axis = 0; axis < 3; axis++) {
            offsets.push_back(cage.offset(point)[axis]);
        }
    }
    return { { "counts", counts }, { "interpolation", scene::item::lattice::name(cage.interpolation()) }, { "offsets", offsets } };
}

/**
 **/
Decoded LatticeCodec::read(std::int64_t /*version*/, const boost::json::object& payload, const Blobs& /*blobs*/,
    const Records& /*records*/) const {
    if (auto fields = exactly(payload, { "counts", "interpolation", "offsets" }); !fields) {
        return std::unexpected(std::move(fields.error()));
    }
    const std::optional<scene::item::lattice::Counts> counts = countsIn(payload.at("counts"));
    if (!counts) {
        return v3d::type::fail("its counts are not three whole numbers a lattice can have");
    }
    const std::optional<scene::item::lattice::Interpolation> interpolation =
        scene::item::lattice::interpolationNamed(word(payload.at("interpolation")));
    if (!interpolation) {
        return v3d::type::fail("its interpolation is not one this build reads");
    }
    scene::item::lattice::Cage cage(*counts, *interpolation);
    std::vector<float> offsets(cage.size() * 3);
    if (!numbers(payload.at("offsets"), offsets.size(), offsets.data())) {
        return v3d::type::fail("its offsets are not three finite numbers for each of its points");
    }
    for (std::size_t point = 0; point < cage.size(); point++) {
        cage.offset(point, glm::vec3(offsets[point * 3], offsets[(point * 3) + 1], offsets[(point * 3) + 2]));
    }
    boost::shared_ptr<scene::item::lattice::Lattice> lattice = boost::make_shared<scene::item::lattice::Lattice>();
    lattice->cage(cage);
    return lattice;
}

};  // namespace v3d::editor::store::codec
