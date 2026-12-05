/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <expected>
#include <optional>
#include <string>

#include "Place.h"

namespace v3d::type {

/**
 * Why a call failed on good use, as the error of a std::expected.
 *
 * A call that can fail on input it does not control, such as a file, a device or a person's
 * request, returns std::expected<T, Failure> and is [[nodiscard]]. A broken precondition is a bug
 * in the caller and throws instead.
 **/
struct Failure final {
    std::string reason;             /**< what failed and why, in words a person can read **/
    std::optional<Place> place;     /**< where in the input, when there is a place to name **/

    /**
     * The failure as one line for a person: the place, then the reason.
     *
     * The place is written "source:line:column: ", leaving out each part that is not known. With
     * no source it is "line L, column C: ". A column is written only with its line.
     **/
    std::string describe() const;
};

/**
 * A failure with no place, ready to return from a call that returns std::expected.
 **/
std::unexpected<Failure> fail(std::string reason);

/**
 * A failure found at a place in the input, ready to return from a call that returns
 * std::expected.
 **/
std::unexpected<Failure> fail(std::string reason, Place place);

};  // namespace v3d::type
