/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Stroke.h"

#include <api/brep/BRep.h>
#include <api/brep/weight/brush/internal/Dabs.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "Brush.h"
#include "Eye.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep::weight::brush {

namespace {

bool finite(const glm::vec3& place) {
    return std::isfinite(place.x) && std::isfinite(place.y) && std::isfinite(place.z);
}

};  // namespace

/**
 **/
Stroke::Stroke(std::unique_ptr<internal::Dabs> dabs) :
    dabs_(std::move(dabs)) {
}

Stroke::~Stroke() = default;
Stroke::Stroke(Stroke&& other) noexcept = default;
Stroke& Stroke::operator=(Stroke&& other) noexcept = default;

/**
 **/
std::expected<Stroke, v3d::type::Failure> Stroke::on(const BRep& shown, const glm::mat4& world, const Brush& brush, const std::optional<Eye>& eye) {
    if (const auto checked = brush.check(); !checked) {
        return std::unexpected(checked.error());
    }
    if (eye && !finite(eye->at)) {
        return v3d::type::fail("the eye of a stroke is at a finite place");
    }
    auto dabs = std::make_unique<internal::Dabs>(shown, world, brush, eye);
    if (dabs->surface().empty()) {
        return v3d::type::fail("the mesh has no face to paint");
    }
    if (!std::ranges::all_of(dabs->surface().positions(), finite)) {
        return v3d::type::fail("the mesh has a point at no finite place");
    }
    return Stroke(std::move(dabs));
}

/**
 **/
std::expected<void, v3d::type::Failure> Stroke::to(const glm::vec3& place) {
    if (!finite(place)) {
        return v3d::type::fail("a stroke is drawn through finite places");
    }
    if (last_) {
        const float apart = std::ceil(glm::distance(*last_, place) / dabs_->brush().radius * STEPS);
        if (!(apart <= static_cast<float>(MOST_STEPS))) {
            return v3d::type::fail("the radius of the brush is too small for the length of the stroke");
        }
        const int steps = static_cast<int>(apart);  // checked: a length over a radius, and at most MOST_STEPS
        for (int step = 1; step < steps; step++) {
            dabs_->set(glm::mix(*last_, place, static_cast<float>(step) / apart));
        }
    }
    dabs_->set(place);
    last_ = place;
    return {};
}

/**
 **/
void Stroke::lift() noexcept {
    last_.reset();
}

/**
 **/
const std::vector<float>& Stroke::shares() const noexcept {
    return dabs_->shares();
}

/**
 **/
std::size_t Stroke::reached() const {
    return static_cast<std::size_t>(std::ranges::count_if(dabs_->shares(), [](float share) { return share > 0.0F; }));  // checked: a count is not negative
}

};  // namespace v3d::brep::weight::brush
