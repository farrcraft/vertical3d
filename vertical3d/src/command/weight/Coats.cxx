/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Coats.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/brush/Coat.h>
#include <api/brep/weight/brush/Keeping.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string>
#include <vector>

#include "Change.h"
#include "Painting.h"

namespace v3d::editor::command::weight {

namespace brep = v3d::brep;
namespace brush = v3d::brep::weight::brush;

/**
 **/
std::size_t reached(const std::vector<brush::Coat>& coats) {
    std::size_t count = 0;
    for (std::size_t point = 0; !coats.empty() && point < coats.front().shares.size(); point++) {
        count += std::ranges::any_of(coats, [point](const brush::Coat& coat) { return coat.shares[point] > 0.0F; }) ? 1 : 0;
    }
    return count;
}

/**
 **/
std::expected<brush::Keeping, v3d::type::Failure> keepingOf(const Change::Subject& subject, const brep::BRep& mesh, const Painting& painting) {
    brush::Keeping keeping{ .limit = painting.limit, .whole = painting.whole };
    for (const std::string& group : painting.locked) {
        const std::expected<brep::Index, v3d::type::Failure> place = subject.placeOf(mesh, group);
        if (!place) {
            return std::unexpected(place.error());
        }
        keeping.locked.push_back(*place);
    }
    return keeping;
}

};  // namespace v3d::editor::command::weight
