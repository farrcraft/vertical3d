/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Curves.h"

#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Curves.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/types.h>
#include <pxr/imaging/hd/basisCurvesSchema.h>
#include <pxr/imaging/hd/basisCurvesTopologySchema.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/tokens.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "Placing.h"
#include "Primvar.h"
#include "Shape.h"
#include "Value.h"

namespace v3d::moya::hydra::prim {

namespace {

std::vector<std::int32_t> integersOf(const PXR_NS::HdIntArrayDataSourceHandle & source) {
    const PXR_NS::VtIntArray given = valueOf(source, PXR_NS::VtIntArray());
    return { given.begin(), given.end() };
}

/** The basis moya evaluates a cubic curve through. **/
std::string basisOf(const PXR_NS::TfToken & basis, std::vector<std::string> & notes) {
    if (basis == PXR_NS::HdTokens->bSpline) {
        return "b-spline";
    }
    if (basis == PXR_NS::HdTokens->catmullRom) {
        return "catmull-rom";
    }
    if (!basis.IsEmpty() && basis != PXR_NS::HdTokens->bezier) {
        notes.push_back("has the basis " + basis.GetString() + ", which moya does not name, so it is evaluated as bezier");
    }
    return "bezier";
}

/** How many values one element of a primvar holds. **/
std::size_t eachOf(const Primvar & primvar) {
    const std::size_t count = primvar.count();
    if (count == 0) {
        return 0;
    }
    if (primvar.type == scene::Type::Integer) {
        return primvar.integers.size() / count;
    }
    if (primvar.type == scene::Type::String) {
        return primvar.strings.size() / count;
    }
    return primvar.floats.size() / count;
}

/**
 * The value a phantom element holds beyond an end of a curve, from the end and the element next to
 * it: a float's by extending the line through them, and any other's the end's.
 **/
template <typename T>
T phantomOf(const T & end, const T & next) {
    if constexpr (std::is_same_v<T, float>) {
        return (2.0F * end) - next;
    } else {
        return end;
    }
}

/**
 * Extends the values of pinned curves, each element of a number of values, with a phantom element
 * before and after each curve's. Each curve has two vertices at least.
 **/
template <typename T>
void extend(std::vector<T> & values, const std::vector<std::int32_t> & counts, std::size_t each) {
    std::vector<T> out;
    out.reserve(values.size() + (counts.size() * 2 * each));
    std::size_t first = 0;
    for (const std::int32_t count : counts) {
        const auto length = static_cast<std::size_t>(count);
        const auto at = [&values, first, each](std::size_t vertex, std::size_t component) { return values[((first + vertex) * each) + component]; };
        for (std::size_t component = 0; component < each; component++) {
            out.push_back(phantomOf(at(0, component), at(1, component)));
        }
        out.insert(out.end(), values.begin() + static_cast<std::ptrdiff_t>(first * each), values.begin() + static_cast<std::ptrdiff_t>((first + length) * each));
        for (std::size_t component = 0; component < each; component++) {
            out.push_back(phantomOf(at(length - 1, component), at(length - 2, component)));
        }
        first += length;
    }
    values = std::move(out);
}

/**
 * Extends a vertex primvar of pinned curves with a phantom element before and after each curve's:
 * a float's by `2 * v[0] - v[1]` and `2 * v[n-1] - v[n-2]`, and any other's by its end. Each curve
 * has two vertices at least.
 **/
void pin(Primvar & primvar, const std::vector<std::int32_t> & counts) {
    const std::size_t each = eachOf(primvar);
    if (primvar.type == scene::Type::Integer) {
        extend(primvar.integers, counts, each);
    } else if (primvar.type == scene::Type::String) {
        extend(primvar.strings, counts, each);
    } else {
        extend(primvar.floats, counts, each);
    }
}

/** Whether every curve has two vertices or more, and the counts make the vertices given. **/
bool pinnable(const std::vector<std::int32_t> & counts, std::size_t vertices) {
    std::size_t sum = 0;
    for (const std::int32_t count : counts) {
        if (count < 2) {
            return false;
        }
        sum += static_cast<std::size_t>(count);
    }
    return sum == vertices;
}

/** Gives each curve's width to each of its vertices. **/
std::vector<float> spread(const std::vector<float> & widths, const std::vector<std::int32_t> & counts) {
    std::vector<float> out;
    for (std::size_t curve = 0; curve < counts.size() && curve < widths.size(); curve++) {
        out.insert(out.end(), static_cast<std::size_t>(std::max(counts[curve], 0)), widths[curve]);
    }
    return out;
}

/** The primvars given for each vertex: the points, vertex widths and vertex primvars. **/
std::vector<Primvar *> byVertexOf(std::optional<Primvar> & points, std::optional<Primvar> & widths, std::vector<Primvar> & primvars) {
    std::vector<Primvar *> byVertex;
    if (points) {
        byVertex.push_back(&*points);
    }
    if (widths && widths->interpolation == scene::Interpolation::Vertex) {
        byVertex.push_back(&*widths);
    }
    for (Primvar & primvar : primvars) {
        if (primvar.interpolation == scene::Interpolation::Vertex) {
            byVertex.push_back(&primvar);
        }
    }
    return byVertex;
}

/** Picks each vertex primvar of a number of points by the curves' indices, when each names one. **/
void index(const std::vector<Primvar *> & byVertex, const std::vector<std::int32_t> & indices, std::size_t points, std::vector<std::string> & notes) {
    if (indices.empty()) {
        return;
    }
    const auto names = [points](std::int32_t index) { return index >= 0 && static_cast<std::size_t>(index) < points; };
    if (!std::ranges::all_of(indices, names)) {
        notes.push_back("has an index of no point, so its indices are left out");
        return;
    }
    const std::vector<std::size_t> places(indices.begin(), indices.end());
    for (Primvar * primvar : byVertex) {
        if (primvar->count() == points) {
            primvar->pick(places);
        }
    }
}

/** Pins curves of a number of points: extends each vertex primvar, and counts the phantoms. **/
void pinAll(const std::vector<Primvar *> & byVertex, std::vector<std::int32_t> & counts, std::size_t points, std::vector<std::string> & notes) {
    if (!pinnable(counts, points)) {
        notes.push_back("is pinned with a curve of fewer than two points, or counts that do not make its points, so it is not pinned");
        return;
    }
    for (Primvar * primvar : byVertex) {
        if (primvar->count() == points) {
            pin(*primvar, counts);
        }
    }
    for (std::int32_t & count : counts) {
        count += 2;
    }
}

/** Gives the curves their widths: a constant one, one spread from each curve, or one a value. **/
void giveWidths(scene::build::Curves & curves, const std::optional<Primvar> & widths, std::vector<std::string> & notes) {
    if (!widths) {
        return;
    }
    if (widths->type != scene::Type::Float || widths->width != 1) {
        notes.push_back("has widths that are not floats, so it takes the constant width");
        return;
    }
    if (widths->interpolation == scene::Interpolation::Constant) {
        curves.constantWidth = widths->floats.empty() ? 1.0F : widths->floats.front();
    } else if (widths->interpolation == scene::Interpolation::Uniform) {
        curves.widths = spread(widths->floats, curves.vertices);
    } else {
        curves.widths = widths->floats;
    }
}

};  // namespace

Shape curvesOf(const PXR_NS::HdContainerDataSourceHandle & prim, float time) {
    Shape shape;
    shape.placing = Placing::read(prim, shape.notes);
    const PXR_NS::HdBasisCurvesTopologySchema topology = PXR_NS::HdBasisCurvesSchema::GetFromParent(prim).GetTopology();
    std::vector<std::int32_t> counts = integersOf(topology.GetCurveVertexCounts());
    const PXR_NS::TfToken basis = valueOf(topology.GetBasis(), PXR_NS::HdTokens->bezier);
    const PXR_NS::TfToken wrap = valueOf(topology.GetWrap(), PXR_NS::HdTokens->nonperiodic);

    scene::build::Curves curves;
    curves.cubic = valueOf(topology.GetType(), PXR_NS::HdTokens->linear) == PXR_NS::HdTokens->cubic;
    curves.basis = basisOf(basis, shape.notes);
    curves.periodic = wrap == PXR_NS::HdTokens->periodic;

    std::vector<Primvar> primvars = Primvar::readAll(prim, time, shape.notes);
    std::optional<Primvar> points = Primvar::take(primvars, "P");
    std::optional<Primvar> widths = Primvar::take(primvars, PXR_NS::HdTokens->widths.GetString());
    const std::vector<Primvar *> byVertex = byVertexOf(points, widths, primvars);
    index(byVertex, integersOf(topology.GetCurveIndices()), points ? points->count() : 0, shape.notes);
    // pinning changes only a cubic curve through a basis that does not pass through its points
    if (wrap == PXR_NS::HdTokens->pinned && curves.cubic && (basis == PXR_NS::HdTokens->bSpline || basis == PXR_NS::HdTokens->catmullRom)) {
        pinAll(byVertex, counts, points ? points->count() : 0, shape.notes);
    }
    curves.vertices = counts;

    const std::optional<scene::Value> made = points ? points->points() : std::nullopt;
    if (points && !made) {
        shape.notes.push_back("has points that are not points of three floats, so it has none");
    }
    curves.points = made.value_or(scene::Value::points({}));
    giveWidths(curves, widths, shape.notes);
    const auto normals = [](const Primvar & primvar) { return primvar.name == "N"; };
    curves.round = std::ranges::none_of(primvars, normals);

    shape.parts.push_back(Shape::Part { .suffix = {}, .kind = "curves", .parameters = curves.parameters(), .primvars = std::move(primvars) });
    return shape;
}

};  // namespace v3d::moya::hydra::prim
