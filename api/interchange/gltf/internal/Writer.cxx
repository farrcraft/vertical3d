/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Writer.h"

#include <api/brep/Triangulation.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Image.h>
#include <api/interchange/Light.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/WeightKeys.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "Looks.h"
#include "Tangents.h"
#include "Uri.h"

#include <boost/json.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::gltf::internal {

namespace {

/**
 * The numbers glTF gives the kinds of data a buffer view holds.
 **/
constexpr std::int64_t ARRAY_BUFFER = 34962;
constexpr std::int64_t ELEMENT_ARRAY_BUFFER = 34963;

/**
 * The numbers glTF gives an accessor's component types.
 **/
constexpr std::int64_t FLOAT = 5126;
constexpr std::int64_t UNSIGNED_INT = 5125;

/**
 * A normal shorter than this has no direction.
 **/
constexpr float SHORTEST = 1.0e-6F;

std::string_view typeOf(std::size_t width) {
    switch (width) {
        case 2:
            return "VEC2";
        case 3:
            return "VEC3";
        case 4:
            return "VEC4";
        default:
            return "SCALAR";
    }
}

std::string_view interpolationOf(Channel::Interpolation interpolation) {
    switch (interpolation) {
        case Channel::Interpolation::Step:
            return "STEP";
        case Channel::Interpolation::CubicSpline:
            return "CUBICSPLINE";
        case Channel::Interpolation::Linear:
            break;
    }
    return "LINEAR";
}

/**
 * How many parts of a mesh an attribute on a domain gives a value for.
 **/
std::size_t partsOf(const Mesh& mesh, mesh::Domain domain) {
    switch (domain) {
        case mesh::Domain::Face:
            return mesh.counts.size();
        case mesh::Domain::Point:
            return mesh.points.size();
        case mesh::Domain::Corner:
            return mesh.indices.size();
        case mesh::Domain::Mesh:
            break;
    }
    return 1;
}

/**
 * The numbers of one value, from x, as glTF stores them.
 **/
template <typename T>
void appendNumbers(const T& value, std::vector<float>* numbers) {
    if constexpr (std::is_same_v<T, bool>) {
        numbers->push_back(value ? 1.0F : 0.0F);
    } else if constexpr (std::is_same_v<T, std::int32_t>) {
        numbers->push_back(static_cast<float>(value));
    } else if constexpr (std::is_same_v<T, float>) {
        numbers->push_back(value);
    } else {
        for (glm::length_t index = 0; index < T::length(); index++) {
            numbers->push_back(value[index]);
        }
    }
}

template <typename T>
constexpr std::size_t widthOf() {
    if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, std::int32_t> || std::is_same_v<T, float>) {
        return 1;
    } else {
        return static_cast<std::size_t>(T::length());
    }
}

/**
 * The Newell normal of a face, which points the way its corners turn, or +y when it has no
 * area.
 **/
glm::vec3 faceNormal(const Mesh& mesh, std::size_t start, std::size_t count) {
    glm::vec3 normal(0.0F);
    for (std::size_t index = 0; index < count; index++) {
        const glm::vec3& at = mesh.points[mesh.indices[start + index]];
        const glm::vec3& next = mesh.points[mesh.indices[start + ((index + 1) % count)]];
        normal += glm::vec3((at.y - next.y) * (at.z + next.z), (at.z - next.z) * (at.x + next.x), (at.x - next.x) * (at.y + next.y));
    }
    return glm::length(normal) > SHORTEST ? glm::normalize(normal) : glm::vec3(0.0F, 1.0F, 0.0F);
}

/**
 * The part of a mesh whose value a corner takes, for an attribute on a domain.
 *
 * @param faceOf the face of each corner
 **/
std::size_t partOf(const Mesh& mesh, const std::vector<std::size_t>& faceOf, mesh::Domain domain, std::size_t corner) {
    switch (domain) {
        case mesh::Domain::Face:
            return faceOf[corner];
        case mesh::Domain::Point:
            return mesh.indices[corner];
        case mesh::Domain::Corner:
            return corner;
        case mesh::Domain::Mesh:
            break;
    }
    return 0;
}

/**
 * The glTF path of a channel of a node's placement.
 **/
std::string_view placementPathOf(Channel::Path path) {
    switch (path) {
        case Channel::Path::Rotation:
            return "rotation";
        case Channel::Path::Scale:
            return "scale";
        default:
            return "translation";
    }
}

/**
 * Whether a channel holds a value for each of its times, and tangents too when it is a spline.
 **/
bool evenKeys(const Channel& channel) {
    const std::size_t count = channel.times.size();
    if (channel.values.size() != count) {
        return false;
    }
    return channel.interpolation != Channel::Interpolation::CubicSpline || (channel.inTangents.size() == count && channel.outTangents.size() == count);
}

boost::json::array arrayOf(std::span<const float> numbers) {
    boost::json::array made;
    for (const float number : numbers) {
        made.emplace_back(number);
    }
    return made;
}

};  // namespace

Writer::Writer(const Scene& scene, const MaterialTools& tools) : scene_(scene), looks_(scene, tools) {
}

void Writer::run(const std::string& folder) {
    document_["asset"] = boost::json::object{ { "version", "2.0" }, { "generator", GENERATOR } };
    looks_.run();
    notes_ = looks_.notes();
    meshWeights_.resize(scene_.meshes.size());
    for (std::size_t mesh = 0; mesh < scene_.meshes.size(); mesh++) {
        meshes_.push_back(addMesh(mesh));
    }
    for (const std::string& extension : looks_.finish(&document_)) {
        use(extension);
    }
    addImages(folder);
    addCameras();
    addLights();
    addNodes();
    addAnimation();
    if (!bytes_.empty()) {
        bytes_.append((4 - (bytes_.size() % 4)) % 4, '\0');
        document_["buffers"] = boost::json::array{ boost::json::object{ { "byteLength", bytes_.size() } } };
    }
}

boost::json::object& Writer::document() {
    return document_;
}

const std::string& Writer::bytes() const {
    return bytes_;
}

const std::vector<std::string>& Writer::notes() const {
    return notes_;
}

const std::vector<Image>& Writer::images() const {
    return looks_.images();
}

void Writer::addImages(const std::string& folder) {
    if (looks_.images().empty()) {
        return;
    }
    boost::json::array images;
    for (const Image& image : looks_.images()) {
        boost::json::object written{ { "name", image.name } };
        if (folder.empty()) {
            // a .jpg starts with FF D8, and every other image held is a png
            written["mimeType"] = image.bytes.starts_with("\xFF\xD8") ? "image/jpeg" : "image/png";
            written["bufferView"] = addView(image.bytes, std::nullopt);
        } else {
            written["uri"] = folder + "/" + uriOf(image.name);
        }
        images.push_back(std::move(written));
    }
    document_["images"] = std::move(images);
}

void Writer::use(std::string_view extension) {
    boost::json::array& used = document_["extensionsUsed"].is_array() ? document_["extensionsUsed"].as_array() :
        document_["extensionsUsed"].emplace_array();
    if (std::ranges::find(used, boost::json::value(extension)) == used.end()) {
        used.emplace_back(extension);
    }
}

std::size_t Writer::addView(std::string_view data, std::optional<std::int64_t> target) {
    bytes_.append((4 - (bytes_.size() % 4)) % 4, '\0');
    boost::json::object view{ { "buffer", 0 }, { "byteOffset", bytes_.size() }, { "byteLength", data.size() } };
    if (target) {
        view["target"] = *target;
    }
    bytes_.append(data);
    boost::json::value& views = document_["bufferViews"];
    boost::json::array& list = views.is_array() ? views.as_array() : views.emplace_array();
    list.push_back(std::move(view));
    return list.size() - 1;
}

std::size_t Writer::addFloats(const std::vector<float>& values, std::size_t width, std::optional<std::int64_t> target, bool bounds) {
    const std::string_view data(reinterpret_cast<const char*>(values.data()), values.size() * sizeof(float));
    const std::size_t view = addView(data, target);
    boost::json::object accessor{ { "bufferView", view }, { "componentType", FLOAT }, { "count", values.size() / width },
        { "type", typeOf(width) } };
    if (bounds) {
        std::vector<float> least(width, std::numeric_limits<float>::max());
        std::vector<float> most(width, std::numeric_limits<float>::lowest());
        for (std::size_t index = 0; index < values.size(); index++) {
            least[index % width] = std::min(least[index % width], values[index]);
            most[index % width] = std::max(most[index % width], values[index]);
        }
        accessor["min"] = arrayOf(least);
        accessor["max"] = arrayOf(most);
    }
    boost::json::value& accessors = document_["accessors"];
    boost::json::array& list = accessors.is_array() ? accessors.as_array() : accessors.emplace_array();
    list.push_back(std::move(accessor));
    return list.size() - 1;
}

std::size_t Writer::addIndices(const std::vector<std::uint32_t>& indices) {
    const std::string_view data(reinterpret_cast<const char*>(indices.data()), indices.size() * sizeof(std::uint32_t));
    const std::size_t view = addView(data, ELEMENT_ARRAY_BUFFER);
    boost::json::value& accessors = document_["accessors"];
    boost::json::array& list = accessors.is_array() ? accessors.as_array() : accessors.emplace_array();
    list.push_back(boost::json::object{ { "bufferView", view }, { "componentType", UNSIGNED_INT }, { "count", indices.size() },
        { "type", "SCALAR" } });
    return list.size() - 1;
}

template <typename T, typename Convert>
void Writer::addColumn(const Mesh& mesh, const std::vector<std::size_t>& faceOf, const std::string& name, const mesh::Attribute<T>& attribute,
    Convert convert, std::vector<Column>* columns) {
    if (attribute.values.size() != partsOf(mesh, attribute.domain)) {
        notes_.push_back("attribute " + attribute.name + " of mesh " + mesh.name + " does not hold one value for each part, so it is left out");
        return;
    }
    Column column{ .name = name, .width = widthOf<T>(), .numbers = {} };
    column.numbers.reserve(mesh.indices.size() * column.width);
    for (std::size_t corner = 0; corner < mesh.indices.size(); corner++) {
        // Read as T, since std::vector<bool> gives a proxy for an element where libc++ is used.
        const T value = attribute.values[partOf(mesh, faceOf, attribute.domain, corner)];
        appendNumbers(convert(value), &column.numbers);
    }
    columns->push_back(std::move(column));
}

Writer::Column Writer::flatNormals(const Mesh& mesh) {
    Column flat{ .name = "NORMAL", .width = 3, .numbers = {} };
    flat.numbers.reserve(mesh.indices.size() * 3);
    std::size_t start = 0;
    for (const std::uint32_t count : mesh.counts) {
        const glm::vec3 normal = faceNormal(mesh, start, count);
        for (std::uint32_t corner = 0; corner < count; corner++) {
            appendNumbers(normal, &flat.numbers);
        }
        start += count;
    }
    return flat;
}

std::vector<Writer::Part> Writer::split(const Mesh& mesh) const {
    std::vector<Part> parts(mesh.slots.size() + 1);
    for (std::size_t slot = 0; slot < mesh.slots.size(); slot++) {
        const std::optional<std::size_t>& material = mesh.slots[slot].material;
        parts[slot].material = material && *material < scene_.materials.size() ? material : std::nullopt;
    }
    for (std::size_t face = 0; face < mesh.counts.size(); face++) {
        const std::int32_t slot = face < mesh.faceSlots.size() ? mesh.faceSlots[face] : Mesh::NO_SLOT;
        const bool worn = slot >= 0 && static_cast<std::size_t>(slot) < mesh.slots.size() && parts[static_cast<std::size_t>(slot)].material.has_value();
        parts[worn ? static_cast<std::size_t>(slot) : mesh.slots.size()].faces.push_back(face);
    }
    std::erase_if(parts, [](const Part& part) { return part.faces.empty(); });
    return parts;
}

bool Writer::coloured(const Mesh& mesh) {
    const std::vector<Part> parts = split(mesh);
    const auto reads = [this](const Part& part) { return !part.material || looks_.reads(*part.material).tinted; };
    if (mesh.colors.empty() || std::ranges::all_of(parts, reads)) {
        return true;
    }
    notes_.push_back("mesh " + mesh.name + "'s colours are written as attributes of its own, because a material it wears does not read them, and glTF multiplies " +
        "every base colour by COLOR_0");
    return false;
}

std::vector<Writer::Column> Writer::columnsOf(const Mesh& mesh, const std::vector<std::size_t>& faceOf) {
    std::vector<Column> columns;
    const auto same = [](const auto& value) { return value; };
    Column positions{ .name = "POSITION", .width = 3, .numbers = {} };
    positions.numbers.reserve(mesh.indices.size() * 3);
    for (const std::uint32_t point : mesh.indices) {
        appendNumbers(mesh.points[point], &positions.numbers);
    }
    columns.push_back(std::move(positions));
    if (mesh.normals) {
        addColumn(mesh, faceOf, "NORMAL", mesh.normals.value(), [](const glm::vec3& normal) {
            return glm::length(normal) > SHORTEST ? glm::normalize(normal) : glm::vec3(0.0F, 1.0F, 0.0F);
        }, &columns);
    }
    if (columns.size() == 1) {
        // a mesh without normals is lit flat, each face by its own
        columns.push_back(flatNormals(mesh));
    }
    for (std::size_t index = 0; index < mesh.uvs.size(); index++) {
        // glTF's v runs down from the top left
        addColumn(mesh, faceOf, "TEXCOORD_" + std::to_string(index), mesh.uvs[index],
            [](const glm::vec2& uv) { return glm::vec2(uv.x, 1.0F - uv.y); }, &columns);
    }
    addMissingUvs(mesh, &columns);
    const bool primary = coloured(mesh);
    for (std::size_t index = 0; index < mesh.colors.size(); index++) {
        const mesh::Attribute<glm::vec4>& colour = mesh.colors[index];
        addColumn(mesh, faceOf, primary ? "COLOR_" + std::to_string(index) : "_" + colour.name, colour, same, &columns);
    }
    for (const mesh::AnyAttribute& other : mesh.others) {
        std::visit(
            [&](const auto& attribute) {
                using Value = std::decay_t<decltype(attribute.values)>::value_type;
                if (attribute.name.empty()) {
                    notes_.push_back("an attribute of mesh " + mesh.name + " has no name, so it is left out");
                    return;
                }
                if constexpr (std::is_same_v<Value, bool> || std::is_same_v<Value, std::int32_t>) {
                    notes_.push_back("attribute " + attribute.name + " of mesh " + mesh.name + " is written as floats, since glTF holds no " +
                        (std::is_same_v<Value, bool> ? "flags" : "whole numbers") + " on a point");
                }
                addColumn(mesh, faceOf, "_" + attribute.name, attribute, same, &columns);
            },
            other);
    }
    addTargets(mesh, faceOf, &columns);
    return columns;
}

void Writer::addTargets(const Mesh& mesh, const std::vector<std::size_t>& faceOf, std::vector<Column>* columns) {
    const bool given = mesh.normals && mesh.normals->values.size() == partsOf(mesh, mesh.normals->domain);
    const bool bends = !given || std::ranges::any_of(mesh.targets, [](const mesh::Target& target) { return !target.normals.empty(); });
    // read before any column is added, since adding one can move the rest
    const Column normals = (*columns)[1];
    for (std::size_t index = 0; index < mesh.targets.size(); index++) {
        const mesh::Target& target = mesh.targets[index];
        const bool whole = target.points.size() == mesh.points.size();
        if (!whole) {
            notes_.push_back("target " + target.name + " of mesh " + mesh.name + " does not hold one offset for each point, so it moves nothing");
        }
        Column points{ .name = "POSITION", .width = 3, .numbers = {}, .target = index };
        points.numbers.reserve(mesh.indices.size() * 3);
        for (const std::uint32_t point : mesh.indices) {
            appendNumbers(whole ? target.points[point] : glm::vec3(0.0F), &points.numbers);
        }
        columns->push_back(std::move(points));
        if (bends) {
            Column turn{ .name = "NORMAL", .width = 3, .numbers = std::vector<float>(normals.numbers.size(), 0.0F), .target = index };
            if (whole) {
                turn.numbers = turned(mesh, target, faceOf, normals);
            }
            columns->push_back(std::move(turn));
        }
    }
}

std::vector<float> Writer::turned(const Mesh& mesh, const mesh::Target& target, const std::vector<std::size_t>& faceOf, const Column& normals) {
    if (!mesh.normals || mesh.normals->values.size() != partsOf(mesh, mesh.normals->domain)) {
        // the mesh is lit by its faces, so each normal goes to its face's as the target has it
        Mesh moved;
        moved.counts = mesh.counts;
        moved.indices = mesh.indices;
        moved.points = mesh.points;
        for (std::size_t point = 0; point < moved.points.size(); point++) {
            moved.points[point] += target.points[point];
        }
        std::vector<float> numbers = flatNormals(moved).numbers;
        for (std::size_t index = 0; index < numbers.size(); index++) {
            numbers[index] -= normals.numbers[index];
        }
        return numbers;
    }
    if (target.normals.size() != mesh.normals->values.size()) {
        return std::vector<float>(normals.numbers.size(), 0.0F);
    }
    std::vector<float> numbers;
    numbers.reserve(normals.numbers.size());
    for (std::size_t corner = 0; corner < mesh.indices.size(); corner++) {
        const std::size_t part = partOf(mesh, faceOf, mesh.normals->domain, corner);
        // the normal is written one long, so its offset is in proportion
        const float length = glm::length(mesh.normals->values[part]);
        appendNumbers(length > SHORTEST ? target.normals[part] / length : glm::vec3(0.0F), &numbers);
    }
    return numbers;
}

std::vector<std::uint32_t> Writer::rowsOf(const std::vector<Column>& columns, const std::vector<std::size_t>& corners, std::vector<std::vector<float>>* streams) {
    std::unordered_map<std::string, std::uint32_t> made;
    std::vector<std::uint32_t> rowOf(columns.front().numbers.size() / columns.front().width);
    streams->assign(columns.size(), {});
    for (const std::size_t corner : corners) {
        std::string key;
        for (const Column& column : columns) {
            key.append(reinterpret_cast<const char*>(column.numbers.data() + (corner * column.width)), column.width * sizeof(float));
        }
        const auto [found, added] = made.try_emplace(std::move(key), static_cast<std::uint32_t>(made.size()));
        rowOf[corner] = found->second;
        if (!added) {
            continue;
        }
        for (std::size_t index = 0; index < columns.size(); index++) {
            const Column& column = columns[index];
            const auto begin = column.numbers.begin() + static_cast<std::ptrdiff_t>(corner * column.width);
            (*streams)[index].insert((*streams)[index].end(), begin, begin + static_cast<std::ptrdiff_t>(column.width));
        }
    }
    return rowOf;
}

Writer::Triangles Writer::trianglesOf(const Mesh& mesh, const Part& part, const std::vector<std::size_t>& startOf) {
    Triangles triangles;
    std::size_t skipped = 0;
    for (const std::size_t face : part.faces) {
        if (mesh.counts[face] < 3) {
            skipped++;
            continue;
        }
        std::vector<glm::vec3> points;
        points.reserve(mesh.counts[face]);
        for (std::uint32_t corner = 0; corner < mesh.counts[face]; corner++) {
            points.push_back(mesh.points[mesh.indices[startOf[face] + corner]]);
        }
        for (const std::array<std::size_t, 3>& triangle : v3d::brep::triangulatePolygon(points)) {
            const std::size_t start = startOf[face];
            triangles.push_back({ start + triangle[0], start + triangle[1], start + triangle[2] });
        }
    }
    if (skipped > 0) {
        notes_.push_back("mesh " + mesh.name + " has " + std::to_string(skipped) + " faces of fewer than three corners, which are left out");
    }
    return triangles;
}

void Writer::addMissingUvs(const Mesh& mesh, std::vector<Column>* columns) {
    std::size_t read = 0;
    for (const Part& part : split(mesh)) {
        read = std::max(read, part.material ? looks_.reads(*part.material).uvSets : 0);
    }
    for (std::size_t set = 0; set < read; set++) {
        const std::string name = "TEXCOORD_" + std::to_string(set);
        if (std::ranges::find(*columns, name, &Column::name) != columns->end()) {
            continue;
        }
        notes_.push_back("mesh " + mesh.name + " lacks UVs that a texture it wears reads, and is given ones of zero");
        Column column{ .name = name, .width = 2, .numbers = {} };
        for (std::size_t corner = 0; corner < mesh.indices.size(); corner++) {
            appendNumbers(glm::vec2(0.0F, 1.0F), &column.numbers);
        }
        columns->push_back(std::move(column));
    }
}

Writer::Column Writer::tangents(const std::vector<Column>& columns, const Triangles& triangles, std::size_t set) {
    const Column& points = columns[0];
    const Column& normals = columns[1];
    const auto uvs = std::ranges::find(columns, "TEXCOORD_" + std::to_string(set), &Column::name);
    const auto three = [](const Column& column, std::size_t corner) {
        const std::size_t at = corner * 3;
        return glm::vec3(column.numbers[at], column.numbers[at + 1], column.numbers[at + 2]);
    };
    std::vector<Corner> corners;
    corners.reserve(triangles.size() * 3);
    for (const std::array<std::size_t, 3>& triangle : triangles) {
        for (const std::size_t corner : triangle) {
            Corner made{ .point = three(points, corner), .normal = three(normals, corner) };
            if (uvs != columns.end()) {
                made.uv = glm::vec2(uvs->numbers[corner * 2], 1.0F - uvs->numbers[(corner * 2) + 1]);
            }
            corners.push_back(made);
        }
    }
    const std::vector<glm::vec4> found = tangentsOf(corners);
    Column column{ .name = "TANGENT", .width = 4, .numbers = std::vector<float>(points.numbers.size() / 3 * 4, 0.0F) };
    std::size_t at = 0;
    for (const std::array<std::size_t, 3>& triangle : triangles) {
        for (const std::size_t corner : triangle) {
            for (glm::length_t index = 0; index < 4; index++) {
                column.numbers[(corner * 4) + static_cast<std::size_t>(index)] = found[at][index];
            }
            at++;
        }
    }
    return column;
}

boost::json::object Writer::primitiveOf(const Mesh& mesh, const Part& part, std::vector<Column> columns, const std::vector<std::size_t>& startOf) {
    const Triangles triangles = trianglesOf(mesh, part, startOf);
    if (triangles.empty()) {
        return {};
    }
    if (const std::optional<std::size_t> set = part.material ? looks_.reads(*part.material).tangents : std::nullopt) {
        columns.push_back(tangents(columns, triangles, *set));
    }
    std::vector<std::size_t> corners;
    for (const std::size_t face : part.faces) {
        for (std::size_t corner = 0; corner < mesh.counts[face] && mesh.counts[face] > 2; corner++) {
            corners.push_back(startOf[face] + corner);
        }
    }
    // a glTF point is each different set of a corner's values
    std::vector<std::vector<float>> streams;
    const std::vector<std::uint32_t> rowOf = rowsOf(columns, corners, &streams);
    std::vector<std::uint32_t> indices;
    indices.reserve(triangles.size() * 3);
    for (const std::array<std::size_t, 3>& triangle : triangles) {
        for (const std::size_t corner : triangle) {
            indices.push_back(rowOf[corner]);
        }
    }
    boost::json::object attributes;
    std::vector<boost::json::object> targets(mesh.targets.size());
    for (std::size_t index = 0; index < columns.size(); index++) {
        const Column& column = columns[index];
        const std::size_t accessor = addFloats(streams[index], column.width, ARRAY_BUFFER, column.name == "POSITION");
        (column.target ? targets[*column.target] : attributes)[column.name] = accessor;
    }
    boost::json::object primitive{ { "attributes", std::move(attributes) }, { "indices", addIndices(indices) },
        { "material", part.material ? *part.material : looks_.plain() } };
    if (!targets.empty()) {
        primitive["targets"] = boost::json::array(targets.begin(), targets.end());
    }
    return primitive;
}

std::vector<float> Writer::weightsOf(const Node& node) const {
    std::vector<float> weights = node.weights;
    weights.resize(scene_.meshes[*node.mesh].targets.size(), 0.0F);
    return weights;
}

void Writer::nameTargets(std::size_t mesh, boost::json::object* written) {
    const std::vector<mesh::Target>& targets = scene_.meshes[mesh].targets;
    if (targets.empty()) {
        return;
    }
    // glTF gives a target no name of its own, and every tool that names one names it here
    boost::json::array names;
    for (const mesh::Target& target : targets) {
        names.emplace_back(target.name);
    }
    (*written)["extras"] = boost::json::object{ { "targetNames", std::move(names) } };
    const auto holder = std::ranges::find(scene_.nodes, std::optional<std::size_t>(mesh), &Node::mesh);
    meshWeights_[mesh] = holder != scene_.nodes.end() ? weightsOf(*holder) : std::vector<float>(targets.size(), 0.0F);
    (*written)["weights"] = arrayOf(meshWeights_[mesh]);
}

std::optional<std::size_t> Writer::addMesh(std::size_t index) {
    const Mesh& mesh = scene_.meshes[index];
    const std::string what = "mesh " + mesh.name;
    std::vector<std::size_t> faceOf;
    std::vector<std::size_t> startOf;
    startOf.reserve(mesh.counts.size());
    for (std::size_t face = 0; face < mesh.counts.size(); face++) {
        startOf.push_back(faceOf.size());
        faceOf.insert(faceOf.end(), mesh.counts[face], face);
    }
    if (faceOf.size() != mesh.indices.size() ||
        std::ranges::any_of(mesh.indices, [&mesh](std::uint32_t point) { return point >= mesh.points.size(); })) {
        notes_.push_back(what + " has faces that do not match its points, so it is left out");
        return std::nullopt;
    }
    // one column for each attribute, each holding the value of every corner
    const std::vector<Column> columns = columnsOf(mesh, faceOf);
    boost::json::array primitives;
    for (const Part& part : split(mesh)) {
        if (boost::json::object primitive = primitiveOf(mesh, part, columns, startOf); !primitive.empty()) {
            primitives.push_back(std::move(primitive));
        }
    }
    if (!mesh.creases.empty() || !mesh.pointCreases.empty()) {
        notes_.push_back(what + " has creases, which glTF cannot hold, so they are left out");
    }
    if (!mesh.pointKeys.empty()) {
        notes_.push_back(what + " has keyed points, which glTF cannot hold, so they are left out");
    }
    if (primitives.empty()) {
        notes_.push_back(what + " has no face, so it is left out");
        return std::nullopt;
    }

    boost::json::object written{ { "primitives", std::move(primitives) } };
    if (!mesh.name.empty()) {
        written["name"] = mesh.name;
    }
    nameTargets(index, &written);
    boost::json::value& meshes = document_["meshes"];
    boost::json::array& list = meshes.is_array() ? meshes.as_array() : meshes.emplace_array();
    list.push_back(std::move(written));
    return list.size() - 1;
}

void Writer::addCameras() {
    if (scene_.cameras.empty()) {
        return;
    }
    boost::json::array cameras;
    for (const Camera& camera : scene_.cameras) {
        boost::json::object written;
        if (camera.projection == Camera::Projection::Orthographic) {
            written["type"] = "orthographic";
            written["orthographic"] = boost::json::object{ { "xmag", camera.magnification.x }, { "ymag", camera.magnification.y },
                { "znear", camera.clipping.x }, { "zfar", camera.clipping.y } };
        } else {
            boost::json::object lens{ { "yfov", camera.yfov }, { "znear", camera.clipping.x } };
            if (camera.clipping.y > 0.0F) {
                lens["zfar"] = camera.clipping.y;
            }
            if (camera.aspect > 0.0F) {
                lens["aspectRatio"] = camera.aspect;
            }
            written["type"] = "perspective";
            written["perspective"] = std::move(lens);
        }
        if (!camera.name.empty()) {
            written["name"] = camera.name;
        }
        cameras.push_back(std::move(written));
    }
    document_["cameras"] = std::move(cameras);
}

void Writer::addLights() {
    if (scene_.lights.empty()) {
        return;
    }
    boost::json::array lights;
    for (const Light& light : scene_.lights) {
        boost::json::object written{ { "color", boost::json::array{ light.colour.r, light.colour.g, light.colour.b } },
            { "intensity", light.intensity * LUMENS_PER_WATT } };
        switch (light.type) {
            case Light::Type::Distant:
                written["type"] = "directional";
                break;
            case Light::Type::Spot:
                written["type"] = "spot";
                written["spot"] = boost::json::object{ { "innerConeAngle", light.innerCone }, { "outerConeAngle", light.outerCone } };
                break;
            case Light::Type::Point:
                written["type"] = "point";
                break;
        }
        if (!light.name.empty()) {
            written["name"] = light.name;
        }
        lights.push_back(std::move(written));
    }
    use("KHR_lights_punctual");
    document_["extensions"].emplace_object()["KHR_lights_punctual"] = boost::json::object{ { "lights", std::move(lights) } };
}

void Writer::addNodes() {
    boost::json::array nodes;
    std::vector<boost::json::array> children(scene_.nodes.size());
    boost::json::array roots;
    for (std::size_t index = 0; index < scene_.nodes.size(); index++) {
        const Node& node = scene_.nodes[index];
        if (node.parent && *node.parent < index) {
            children[*node.parent].emplace_back(index);
        } else {
            roots.emplace_back(index);
        }
        nodes.push_back(nodeOf(node));
    }
    for (std::size_t index = 0; index < nodes.size(); index++) {
        if (!children[index].empty()) {
            nodes[index].as_object()["children"] = std::move(children[index]);
        }
    }
    boost::json::object scene;
    if (!roots.empty()) {
        scene["nodes"] = std::move(roots);
    }
    document_["scene"] = 0;
    document_["scenes"] = boost::json::array{ std::move(scene) };
    if (!nodes.empty()) {
        document_["nodes"] = std::move(nodes);
    }
}

boost::json::object Writer::nodeOf(const Node& node) {
    boost::json::object written;
    if (!node.name.empty()) {
        written["name"] = node.name;
    }
    const glm::vec3& position = node.placement.position;
    if (position != glm::vec3(0.0F)) {
        written["translation"] = boost::json::array{ position.x, position.y, position.z };
    }
    const glm::quat rotation = glm::normalize(node.placement.rotation);
    if (rotation != glm::identity<glm::quat>()) {
        written["rotation"] = boost::json::array{ rotation.x, rotation.y, rotation.z, rotation.w };
    }
    const glm::vec3& scale = node.placement.scale;
    if (scale != glm::vec3(1.0F)) {
        written["scale"] = boost::json::array{ scale.x, scale.y, scale.z };
    }
    if (node.mesh && *node.mesh < meshes_.size() && meshes_[*node.mesh]) {
        written["mesh"] = *meshes_[*node.mesh];
        if (!node.weights.empty() && node.weights.size() != meshWeights_[*node.mesh].size()) {
            notes_.push_back("node " + node.name + " does not hold one weight for each target of its mesh, so the rest are zero");
        }
        if (const std::vector<float> weights = weightsOf(node); weights != meshWeights_[*node.mesh]) {
            written["weights"] = arrayOf(weights);
        }
    }
    if (node.camera && *node.camera < scene_.cameras.size()) {
        written["camera"] = *node.camera;
    }
    boost::json::object extensions;
    if (node.light && *node.light < scene_.lights.size()) {
        extensions["KHR_lights_punctual"] = boost::json::object{ { "light", *node.light } };
    }
    if (!node.visible) {
        use("KHR_node_visibility");
        extensions["KHR_node_visibility"] = boost::json::object{ { "visible", false } };
    } else if (!node.renders) {
        notes_.push_back("node " + node.name + " is seen and not rendered, which glTF cannot say, so it is written as rendered");
    }
    if (!extensions.empty()) {
        written["extensions"] = std::move(extensions);
    }
    if (node.curves) {
        notes_.push_back("node " + node.name + " holds curves, which glTF cannot hold, so they are left out");
    }
    return written;
}

std::vector<Writer::Pointer> Writer::pointersOf(const Channel& channel) const {
    const Node& node = scene_.nodes[channel.node];
    if (node.camera && *node.camera < scene_.cameras.size()) {
        std::vector<Pointer> pointers = lensPointersOf(channel.path, scene_.cameras[*node.camera], *node.camera);
        if (!pointers.empty()) {
            return pointers;
        }
    }
    if (node.light && *node.light < scene_.lights.size()) {
        return emissionPointersOf(channel.path, scene_.lights[*node.light], *node.light);
    }
    return {};
}

std::vector<Writer::Pointer> Writer::lensPointersOf(Channel::Path path, const Camera& camera, std::size_t index) {
    const bool perspective = camera.projection == Camera::Projection::Perspective;
    const std::string lens = "/cameras/" + std::to_string(index) + (perspective ? "/perspective/" : "/orthographic/");
    switch (path) {
        case Channel::Path::Yfov:
            if (perspective) {
                return { { lens + "yfov", 0, 1, 1.0F } };
            }
            break;
        case Channel::Path::Magnification:
            if (!perspective) {
                return { { lens + "xmag", 0, 1, 1.0F }, { lens + "ymag", 1, 1, 1.0F } };
            }
            break;
        case Channel::Path::Clipping:
            // a perspective camera with no far plane has no zfar to key
            if (perspective && camera.clipping.y <= 0.0F) {
                return { { lens + "znear", 0, 1, 1.0F } };
            }
            return { { lens + "znear", 0, 1, 1.0F }, { lens + "zfar", 1, 1, 1.0F } };
        default:
            break;
    }
    return {};
}

std::vector<Writer::Pointer> Writer::emissionPointersOf(Channel::Path path, const Light& light, std::size_t index) {
    const std::string emission = "/extensions/KHR_lights_punctual/lights/" + std::to_string(index) + "/";
    switch (path) {
        case Channel::Path::Colour:
            return { { emission + "color", 0, 3, 1.0F } };
        case Channel::Path::Intensity:
            return { { emission + "intensity", 0, 1, LUMENS_PER_WATT } };
        case Channel::Path::Cone:
            if (light.type == Light::Type::Spot) {
                return { { emission + "spot/outerConeAngle", 0, 1, 1.0F }, { emission + "spot/innerConeAngle", 1, 1, 1.0F } };
            }
            break;
        default:
            break;
    }
    return {};
}

std::size_t Writer::addSampler(const Channel& channel, std::size_t times, std::size_t first, std::size_t width, float factor,
    boost::json::array* samplers) {
    const bool cubic = channel.interpolation == Channel::Interpolation::CubicSpline;
    std::vector<float> values;
    const auto add = [&values, first, width, factor](const glm::vec4& value) {
        for (std::size_t index = first; index < first + width; index++) {
            values.push_back(value[static_cast<glm::length_t>(index)] * factor);
        }
    };
    for (std::size_t key = 0; key < channel.times.size(); key++) {
        if (cubic) {
            add(channel.inTangents[key]);
        }
        add(channel.values[key]);
        if (cubic) {
            add(channel.outTangents[key]);
        }
    }
    samplers->push_back(boost::json::object{ { "input", times }, { "output", addFloats(values, width, std::nullopt, false) },
        { "interpolation", interpolationOf(channel.interpolation) } });
    return samplers->size() - 1;
}

void Writer::addWeightKeys(boost::json::array* samplers, boost::json::array* channels) {
    for (const WeightKeys& keys : scene_.weightKeys) {
        const Node* node = keys.node < scene_.nodes.size() ? &scene_.nodes[keys.node] : nullptr;
        const bool held = node != nullptr && node->mesh && *node->mesh < meshes_.size() && meshes_[*node->mesh];
        const std::size_t targets = held ? scene_.meshes[*node->mesh].targets.size() : 0;
        if (!fits(keys, targets)) {
            notes_.push_back("the keyed weights of node " + (node != nullptr ? node->name : std::string()) +
                " do not match the targets of a mesh it holds, so they are left out");
            continue;
        }
        std::vector<float> outputs;
        const auto add = [&outputs, targets](const std::vector<float>& weights, std::size_t key) {
            const auto first = weights.begin() + static_cast<std::ptrdiff_t>(key * targets);
            outputs.insert(outputs.end(), first, first + static_cast<std::ptrdiff_t>(targets));
        };
        const bool cubic = keys.interpolation == Channel::Interpolation::CubicSpline;
        for (std::size_t key = 0; key < keys.times.size(); key++) {
            if (cubic) {
                add(keys.inTangents, key);
            }
            add(keys.values, key);
            if (cubic) {
                add(keys.outTangents, key);
            }
        }
        const std::size_t times = addFloats(keys.times, 1, std::nullopt, true);
        samplers->push_back(boost::json::object{ { "input", times }, { "output", addFloats(outputs, 1, std::nullopt, false) },
            { "interpolation", interpolationOf(keys.interpolation) } });
        channels->push_back(boost::json::object{ { "sampler", samplers->size() - 1 }, { "target", { { "node", keys.node }, { "path", "weights" } } } });
    }
}

void Writer::addAnimation() {
    using Path = Channel::Path;
    boost::json::array samplers;
    boost::json::array channels;
    for (const Channel& channel : scene_.channels) {
        if (channel.node >= scene_.nodes.size() || channel.times.empty()) {
            continue;
        }
        const std::string& name = scene_.nodes[channel.node].name;
        if (!evenKeys(channel)) {
            notes_.push_back("the keys of node " + name + " do not each have a value, so they are left out");
            continue;
        }
        if (channel.path == Path::Translation || channel.path == Path::Rotation || channel.path == Path::Scale) {
            const std::size_t times = addFloats(channel.times, 1, std::nullopt, true);
            const std::size_t width = channel.path == Path::Rotation ? 4 : 3;
            const std::size_t sampler = addSampler(channel, times, 0, width, 1.0F, &samplers);
            channels.push_back(boost::json::object{ { "sampler", sampler },
                { "target", { { "node", channel.node }, { "path", placementPathOf(channel.path) } } } });
            continue;
        }
        const std::vector<Pointer> pointers = pointersOf(channel);
        if (pointers.empty()) {
            notes_.push_back("the keys of node " + name + " on a camera or light that cannot hold them are left out");
            continue;
        }
        use("KHR_animation_pointer");
        const std::size_t times = addFloats(channel.times, 1, std::nullopt, true);
        for (const Pointer& pointer : pointers) {
            const std::size_t sampler = addSampler(channel, times, pointer.first, pointer.width, pointer.factor, &samplers);
            const boost::json::object target{ { "path", "pointer" },
                { "extensions", { { "KHR_animation_pointer", { { "pointer", pointer.path } } } } } };
            channels.push_back(boost::json::object{ { "sampler", sampler }, { "target", target } });
        }
    }
    addWeightKeys(&samplers, &channels);
    if (!channels.empty()) {
        document_["animations"] = boost::json::array{ boost::json::object{ { "channels", std::move(channels) },
            { "samplers", std::move(samplers) } } };
    }
}

};  // namespace v3d::interchange::gltf::internal
