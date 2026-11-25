/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Failure.h"
#include "Place.h"

#include <expected>
#include <optional>
#include <string>
#include <utility>

namespace v3d::type {

std::string Failure::describe() const {
    if (!place) {
        return reason;
    }
    std::string prefix;
    if (!place->source.empty()) {
        prefix = place->source;
        if (place->line > 0) {
            prefix += ":" + std::to_string(place->line);
            if (place->column > 0) {
                prefix += ":" + std::to_string(place->column);
            }
        }
    } else if (place->line > 0) {
        prefix = "line " + std::to_string(place->line);
        if (place->column > 0) {
            prefix += ", column " + std::to_string(place->column);
        }
    }
    if (prefix.empty()) {
        return reason;
    }
    return prefix + ": " + reason;
}

std::unexpected<Failure> fail(std::string reason) {
    return std::unexpected(Failure{.reason = std::move(reason), .place = std::nullopt});
}

std::unexpected<Failure> fail(std::string reason, Place place) {
    return std::unexpected(Failure{.reason = std::move(reason), .place = std::move(place)});
}

};  // namespace v3d::type
