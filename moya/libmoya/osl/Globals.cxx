/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/Globals.h>

#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/osl/Point.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/library/Point.h>

#include <cstdint>

#include <glm/geometric.hpp>

namespace v3d::moya::osl {

library::Point globalsOf(const kernel::surface::Surfaces & surfaces, const kernel::geometry::Hit & hit, const kernel::geometry::Ray & ray,
    const kernel::surface::ShadingPoint & point, std::uint32_t rayType) {
    kernel::surface::ShadingPoint met = point;
    met.incident = glm::dot(ray.direction, ray.direction) > 0.0F ? glm::normalize(ray.direction) : ray.direction;
    met.instance = hit.depth > 0U && hit.depth <= kernel::geometry::kInstanceDepth ? hit.instances[hit.depth - 1U] : kernel::geometry::kNoPrimitive;
    return kernel::osl::pointOf(surfaces, met, rayType);
}

library::Point globalsOf(const kernel::surface::Surfaces & surfaces, const kernel::surface::ShadingPoint & point) {
    return kernel::osl::pointOf(surfaces, point);
}

};  // namespace v3d::moya::osl
