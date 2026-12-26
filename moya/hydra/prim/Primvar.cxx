/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Primvar.h"

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <pxr/base/gf/half.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/matrix4f.h>
#include <pxr/base/gf/vec2d.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/base/gf/vec2h.h>
#include <pxr/base/gf/vec3d.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/gf/vec3h.h>
#include <pxr/base/gf/vec4d.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/base/gf/vec4h.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/primvarSchema.h>
#include <pxr/imaging/hd/primvarsSchema.h>
#include <pxr/imaging/hd/tokens.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "Value.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::hydra::prim {

namespace {

/** The floats of a 4 by 4 matrix. **/
constexpr std::size_t kMatrixFloats = 16;

/** The namespace of the primvars that bind a prim to a skeleton, such as its joints' weights. **/
constexpr std::string_view kSkinning = "skel:";

/** One component of an element: the element itself for a scalar. **/
template <typename T>
float componentOf(const T & element, std::size_t component) {
    if constexpr (std::is_arithmetic_v<T> || std::is_same_v<T, PXR_NS::GfHalf>) {
        return static_cast<float>(element);
    } else {
        return static_cast<float>(element[component]);
    }
}

/** Adds the floats of a T, or of an array of them, each of N components. Whether it held one. **/
template <typename T, std::size_t N>
bool floatsOf(const PXR_NS::VtValue & value, std::vector<float> & out) {
    const auto add = [&out](const T & element) {
        for (std::size_t component = 0; component < N; component++) {
            out.push_back(componentOf(element, component));
        }
    };
    if (value.IsHolding<PXR_NS::VtArray<T>>()) {
        for (const T & element : value.UncheckedGet<PXR_NS::VtArray<T>>()) {
            add(element);
        }
        return true;
    }
    if (value.IsHolding<T>()) {
        add(value.UncheckedGet<T>());
        return true;
    }
    return false;
}

/** Adds the floats of a matrix, or of an array of them. A Gf matrix's row is a glm column. **/
template <typename T>
bool matricesOf(const PXR_NS::VtValue & value, std::vector<float> & out) {
    const auto add = [&out](const T & matrix) {
        for (int column = 0; column < 4; column++) {
            for (int row = 0; row < 4; row++) {
                out.push_back(static_cast<float>(matrix[column][row]));
            }
        }
    };
    if (value.IsHolding<PXR_NS::VtArray<T>>()) {
        for (const T & matrix : value.UncheckedGet<PXR_NS::VtArray<T>>()) {
            add(matrix);
        }
        return true;
    }
    if (value.IsHolding<T>()) {
        add(value.UncheckedGet<T>());
        return true;
    }
    return false;
}

/** Adds the elements of a T, or of an array of them, each made an Out. Whether it held one. **/
template <typename T, typename Out, typename Make>
bool elementsOf(const PXR_NS::VtValue & value, std::vector<Out> & out, Make make) {
    if (value.IsHolding<PXR_NS::VtArray<T>>()) {
        for (const T & element : value.UncheckedGet<PXR_NS::VtArray<T>>()) {
            out.push_back(make(element));
        }
        return true;
    }
    if (value.IsHolding<T>()) {
        out.push_back(make(value.UncheckedGet<T>()));
        return true;
    }
    return false;
}

/** The type a vector of three takes from its role. **/
scene::Type tripleOf(const PXR_NS::TfToken & role) {
    if (role == PXR_NS::HdPrimvarSchemaTokens->color) {
        return scene::Type::Colour;
    }
    if (role == PXR_NS::HdPrimvarSchemaTokens->point) {
        return scene::Type::Point;
    }
    if (role == PXR_NS::HdPrimvarSchemaTokens->normal) {
        return scene::Type::Normal;
    }
    if (role == PXR_NS::HdPrimvarSchemaTokens->vector) {
        return scene::Type::Vector;
    }
    return scene::Type::Float;
}

/** The scene's interpolation for Hydra's, or why a geometry cannot hold it. **/
std::expected<scene::Interpolation, v3d::type::Failure> interpolationOf(const PXR_NS::TfToken & interpolation) {
    if (interpolation.IsEmpty() || interpolation == PXR_NS::HdPrimvarSchemaTokens->constant) {
        return scene::Interpolation::Constant;
    }
    if (interpolation == PXR_NS::HdPrimvarSchemaTokens->uniform) {
        return scene::Interpolation::Uniform;
    }
    if (interpolation == PXR_NS::HdPrimvarSchemaTokens->varying) {
        return scene::Interpolation::Varying;
    }
    if (interpolation == PXR_NS::HdPrimvarSchemaTokens->vertex) {
        return scene::Interpolation::Vertex;
    }
    if (interpolation == PXR_NS::HdPrimvarSchemaTokens->faceVarying) {
        return scene::Interpolation::FaceVarying;
    }
    return v3d::type::fail("is interpolated by " + interpolation.GetString() + ", which a geometry does not hold");
}

/** Reads a value's elements into a primvar of the type they make. Whether moya holds the type. **/
bool valuesOf(const PXR_NS::VtValue & value, const PXR_NS::TfToken & role, Primvar & out) {
    out.width = 1;
    if (floatsOf<float, 1>(value, out.floats) || floatsOf<double, 1>(value, out.floats) || floatsOf<PXR_NS::GfHalf, 1>(value, out.floats)) {
        out.type = scene::Type::Float;
        return true;
    }
    if (floatsOf<PXR_NS::GfVec2f, 2>(value, out.floats) || floatsOf<PXR_NS::GfVec2d, 2>(value, out.floats) ||
        floatsOf<PXR_NS::GfVec2h, 2>(value, out.floats)) {
        out.type = scene::Type::Float;
        out.width = 2;
        return true;
    }
    if (floatsOf<PXR_NS::GfVec3f, 3>(value, out.floats) || floatsOf<PXR_NS::GfVec3d, 3>(value, out.floats) ||
        floatsOf<PXR_NS::GfVec3h, 3>(value, out.floats)) {
        out.type = tripleOf(role);
        out.width = out.type == scene::Type::Float ? 3 : 1;
        return true;
    }
    if (floatsOf<PXR_NS::GfVec4f, 4>(value, out.floats) || floatsOf<PXR_NS::GfVec4d, 4>(value, out.floats) ||
        floatsOf<PXR_NS::GfVec4h, 4>(value, out.floats)) {
        out.type = scene::Type::Float;
        out.width = 4;
        return true;
    }
    if (matricesOf<PXR_NS::GfMatrix4d>(value, out.floats) || matricesOf<PXR_NS::GfMatrix4f>(value, out.floats)) {
        out.type = scene::Type::Matrix;
        return true;
    }
    const auto integer = [](int element) { return static_cast<std::int32_t>(element); };
    const auto truth = [](bool element) { return element ? 1 : 0; };
    if (elementsOf<int>(value, out.integers, integer) || elementsOf<bool>(value, out.integers, truth)) {
        out.type = scene::Type::Integer;
        return true;
    }
    const auto text = [](const std::string & element) { return element; };
    const auto token = [](const PXR_NS::TfToken & element) { return element.GetString(); };
    if (elementsOf<std::string>(value, out.strings, text) || elementsOf<PXR_NS::TfToken>(value, out.strings, token)) {
        out.type = scene::Type::String;
        return true;
    }
    return false;
}

};  // namespace

std::expected<Primvar, v3d::type::Failure> Primvar::read(const std::string & name, const PXR_NS::HdPrimvarSchema & schema, float time) {
    Primvar primvar;
    primvar.name = name;
    const PXR_NS::HdTokenDataSourceHandle interpolation = schema.GetInterpolation();
    const std::expected<scene::Interpolation, v3d::type::Failure> interpolated =
        interpolationOf(interpolation ? interpolation->GetTypedValue(0.0F) : PXR_NS::TfToken());
    if (!interpolated) {
        return std::unexpected(interpolated.error());
    }
    primvar.interpolation = *interpolated;
    if (const PXR_NS::HdIntDataSourceHandle size = schema.GetElementSize(); size && size->GetTypedValue(0.0F) > 1) {
        return v3d::type::fail("holds " + std::to_string(size->GetTypedValue(0.0F)) + " values an element, and moya holds one");
    }
    const PXR_NS::HdSampledDataSourceHandle source = schema.GetFlattenedPrimvarValue();
    if (!source) {
        return v3d::type::fail("has no value");
    }
    const PXR_NS::VtValue value = source->GetValue(time);
    const PXR_NS::HdTokenDataSourceHandle role = schema.GetRole();
    if (!valuesOf(value, role ? role->GetTypedValue(0.0F) : PXR_NS::TfToken(), primvar)) {
        return v3d::type::fail("holds a " + value.GetTypeName() + ", which moya does not hold");
    }
    if (primvar.type == scene::Type::Colour) {
        if (const PXR_NS::HdTokenDataSourceHandle space = schema.GetColorSpace()) {
            primvar.space = space->GetTypedValue(0.0F).GetString();
        }
    }
    return primvar;
}

std::expected<Primvar, v3d::type::Failure> Primvar::of(const std::string & name, const PXR_NS::VtValue & value, const PXR_NS::TfToken & role) {
    Primvar primvar;
    primvar.name = name;
    if (!valuesOf(value, role, primvar)) {
        return v3d::type::fail("holds a " + value.GetTypeName() + ", which moya does not hold");
    }
    return primvar;
}

std::string Primvar::nameOf(const std::string & name) {
    static const std::map<std::string, std::string> renamed { { PXR_NS::HdTokens->points.GetString(), "P" }, { PXR_NS::HdTokens->normals.GetString(), "N" },
        { PXR_NS::HdTokens->displayColor.GetString(), "Cs" }, { PXR_NS::HdTokens->displayOpacity.GetString(), "Os" } };
    const auto found = renamed.find(name);
    return found != renamed.end() ? found->second : name;
}

std::vector<Primvar> Primvar::readAll(const PXR_NS::HdContainerDataSourceHandle & prim, float time, std::vector<std::string> & notes) {
    std::vector<Primvar> primvars;
    const PXR_NS::HdPrimvarsSchema schema = PXR_NS::HdPrimvarsSchema::GetFromParent(prim);
    if (!schema) {
        return primvars;
    }
    std::set<PXR_NS::TfToken> named;
    for (const PXR_NS::TfToken & name : schema.GetPrimvarNames()) {
        // a primvar in moya's namespace sets one of moya's parameters. A computed primvar is named
        // twice, once as authored and once as computed
        if (name.GetString().starts_with(kNamespace) || name.GetString().starts_with(kSkinning) || !named.insert(name).second) {
            continue;
        }
        // a stage's prim names its points and normals whether or not they are authored
        const PXR_NS::HdPrimvarSchema given = schema.GetPrimvar(name);
        if (!given) {
            continue;
        }
        std::expected<Primvar, v3d::type::Failure> read = Primvar::read(nameOf(name.GetString()), given, time);
        if (!read) {
            notes.push_back("has the primvar " + name.GetString() + ", which " + read.error().describe() + ", so it is left out");
            continue;
        }
        primvars.push_back(std::move(*read));
    }
    return primvars;
}

std::optional<Primvar> Primvar::take(std::vector<Primvar> & primvars, const std::string & name) {
    const auto found = std::ranges::find(primvars, name, &Primvar::name);
    if (found == primvars.end()) {
        return std::nullopt;
    }
    Primvar taken = std::move(*found);
    primvars.erase(found);
    return taken;
}

std::optional<scene::Value> Primvar::points() const {
    if (type != scene::Type::Point && (type != scene::Type::Float || width != 3)) {
        return std::nullopt;
    }
    std::vector<glm::vec3> made(floats.size() / 3);
    for (std::size_t point = 0; point < made.size(); point++) {
        made[point] = glm::vec3 { floats[point * 3], floats[(point * 3) + 1], floats[(point * 3) + 2] };
    }
    return scene::Value::points(made);
}

std::size_t Primvar::count() const {
    switch (type) {
        case scene::Type::Integer:
            return integers.size();
        case scene::Type::String:
            return strings.size();
        case scene::Type::Float:
            return floats.size() / width;
        default:
            return floats.size() / scene::floatsOf(type);
    }
}

void Primvar::pick(const std::vector<std::size_t> & places) {
    if (type == scene::Type::Integer) {
        std::vector<std::int32_t> picked;
        picked.reserve(places.size());
        for (const std::size_t place : places) {
            picked.push_back(integers[place]);
        }
        integers = std::move(picked);
    } else if (type == scene::Type::String) {
        std::vector<std::string> picked;
        picked.reserve(places.size());
        for (const std::size_t place : places) {
            picked.push_back(strings[place]);
        }
        strings = std::move(picked);
    } else {
        const std::size_t each = type == scene::Type::Float ? width : scene::floatsOf(type);
        std::vector<float> picked;
        picked.reserve(places.size() * each);
        for (const std::size_t place : places) {
            picked.insert(picked.end(), floats.begin() + static_cast<std::ptrdiff_t>(place * each),
                floats.begin() + static_cast<std::ptrdiff_t>((place + 1) * each));
        }
        floats = std::move(picked);
    }
}

scene::Declaration Primvar::declaration() const {
    scene::Value value;
    switch (type) {
        case scene::Type::Integer:
            value = scene::Value::integers(integers);
            break;
        case scene::Type::String:
            value = scene::Value::strings(strings);
            break;
        case scene::Type::Float:
            value = scene::Value::floats(floats);
            break;
        case scene::Type::Matrix: {
            std::vector<glm::mat4> matrices(floats.size() / kMatrixFloats);
            for (std::size_t matrix = 0; matrix < matrices.size(); matrix++) {
                for (std::size_t at = 0; at < kMatrixFloats; at++) {
                    matrices[matrix][static_cast<glm::length_t>(at / 4)][static_cast<glm::length_t>(at % 4)] = floats[(matrix * kMatrixFloats) + at];
                }
            }
            value = scene::Value::matrices(matrices);
            break;
        }
        default: {
            std::vector<glm::vec3> triples(floats.size() / 3);
            for (std::size_t triple = 0; triple < triples.size(); triple++) {
                triples[triple] = glm::vec3 { floats[triple * 3], floats[(triple * 3) + 1], floats[(triple * 3) + 2] };
            }
            if (type == scene::Type::Colour) {
                value = scene::Value::colours(triples, space);
            } else if (type == scene::Type::Point) {
                value = scene::Value::points(triples);
            } else if (type == scene::Type::Normal) {
                value = scene::Value::normals(triples);
            } else {
                value = scene::Value::vectors(triples);
            }
            break;
        }
    }
    return scene::Declaration { .name = name,
        .type = type,
        .count = scene::Declaration::kAny,
        .width = width,
        .fallback = value,
        .interpolation = interpolation };
}

};  // namespace v3d::moya::hydra::prim
