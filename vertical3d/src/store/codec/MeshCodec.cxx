/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "MeshCodec.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Influence.h>
#include <api/material/Id.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/store/Blob.h>
#include <vertical3d/src/store/Buffer.h>
#include <vertical3d/src/store/Bytes.h>
#include <vertical3d/src/store/Cursor.h>
#include <vertical3d/src/store/Payload.h>
#include <vertical3d/src/store/Records.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "Codec.h"

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::store::codec {
namespace {

/**
 * The domains and types as a blob stores them: each is stored as its place in the list.
 **/
constexpr std::array<v3d::brep::Domain, 4> DOMAINS = { v3d::brep::Domain::Point, v3d::brep::Domain::Edge, v3d::brep::Domain::Face, v3d::brep::Domain::Corner };
constexpr std::array<v3d::brep::Type, 9> TYPES = { v3d::brep::Type::Bool, v3d::brep::Type::Int, v3d::brep::Type::Float, v3d::brep::Type::Float2,
v3d::brep::Type::Float3, v3d::brep::Type::Float4, v3d::brep::Type::Uv, v3d::brep::Type::Color, v3d::brep::Type::Weights };

/**
 * The blob role of the attribute at a place in the mesh's order.
 **/
std::string attributeRole(std::size_t place) {
    return "attribute " + std::to_string(place);
}

/**
 * @return a code's place in a list, or the list's size when the code is not in it
 **/
template <typename T, std::size_t N>
std::uint32_t codeOf(const std::array<T, N>& list, T value) {
    return static_cast<std::uint32_t>(std::ranges::find(list, value) - list.begin());
}

/**
 * @return how many bytes one value of a type takes in a blob. A Weights has no fixed size
 **/
std::size_t valueSize(v3d::brep::Type type) {
    switch (type) {
        case v3d::brep::Type::Bool:
            return 1;
        case v3d::brep::Type::Int:
        case v3d::brep::Type::Float:
            return sizeof(float);
        case v3d::brep::Type::Float2:
        case v3d::brep::Type::Uv:
            return 2 * sizeof(float);
        case v3d::brep::Type::Float3:
            return 3 * sizeof(float);
        default:
            return 4 * sizeof(float);
    }
}

/**
 * Write the weight groups of each point in an order, as three arrays: how many groups each point is
 * in, then every point's groups in turn, then its weight in each.
 **/
void putWeights(std::vector<std::byte>* bytes, const std::vector<v3d::brep::weight::Influences>& lists, const std::vector<v3d::brep::Index>& order) {
    for (const v3d::brep::Index at : order) {
        put(bytes, static_cast<std::uint32_t>(lists[at].size()));
    }
    for (const v3d::brep::Index at : order) {
        for (const v3d::brep::weight::Influence& influence : lists[at]) {
            put(bytes, influence.group);
        }
    }
    for (const v3d::brep::Index at : order) {
        for (const v3d::brep::weight::Influence& influence : lists[at]) {
            put(bytes, influence.weight);
        }
    }
}

/**
 * Write one value of each element in an order.
 **/
void putValues(std::vector<std::byte>* bytes, const v3d::brep::Values& values, const std::vector<v3d::brep::Index>& order) {
    std::visit([&](const auto& held) {
        using Element = std::decay_t<decltype(held)>::value_type;
        if constexpr (std::is_same_v<Element, v3d::brep::weight::Influences>) {
            putWeights(bytes, held, order);
        } else {
            for (const v3d::brep::Index at : order) {
                const Element value = held[at];
                if constexpr (std::is_same_v<Element, bool>) {
                    put(bytes, static_cast<std::uint8_t>(value ? 1 : 0));
                } else if constexpr (std::is_same_v<Element, std::int32_t> || std::is_same_v<Element, float>) {
                    put(bytes, value);
                } else {
                    for (glm::length_t component = 0; component < Element::length(); component++) {
                        put(bytes, value[component]);
                    }
                }
            }
        }
    }, values);
}

/**
 * Read a vector's components.
 * @return whether every one read is finite. The first that is not ends the read
 **/
template <typename Vector>
bool readVector(Cursor* cursor, Vector* value) {
    for (glm::length_t component = 0; component < Vector::length(); component++) {
        (*value)[component] = cursor->next<float>();
        if (!std::isfinite((*value)[component])) {
            return false;
        }
    }
    return true;
}

/**
 * Read the weight groups of count points, as putWeights() writes them.
 *
 * @param size how many bytes they take
 **/
std::expected<v3d::brep::Values, v3d::type::Failure> readWeights(Cursor* cursor, std::size_t count, std::size_t size) {
    constexpr std::size_t ENTRY = sizeof(std::uint32_t) + sizeof(float);
    const std::unexpected<v3d::type::Failure> unfilled = v3d::type::fail("an attribute does not fill its blob exactly");
    if (count > size / sizeof(std::uint32_t)) {
        return unfilled;
    }
    const std::size_t room = size - (count * sizeof(std::uint32_t));
    std::vector<std::uint32_t> lengths(count);
    std::size_t entries = 0;
    for (std::uint32_t& length : lengths) {
        length = cursor->next<std::uint32_t>();
        entries += length;
        if (entries > room / ENTRY) {
            return unfilled;
        }
    }
    if (entries * ENTRY != room) {
        return unfilled;
    }
    std::vector<v3d::brep::weight::Influences> lists(count);
    for (std::size_t point = 0; point < count; point++) {
        lists[point].resize(lengths[point]);
        for (v3d::brep::weight::Influence& influence : lists[point]) {
            influence.group = cursor->next<std::uint32_t>();
        }
    }
    for (v3d::brep::weight::Influences& list : lists) {
        for (v3d::brep::weight::Influence& influence : list) {
            influence.weight = cursor->next<float>();
        }
    }
    return lists;
}

/**
 * Read count values of a type other than Weights into values, which holds none of the alternative
 * its type gives.
 **/
std::expected<void, v3d::type::Failure> readValues(Cursor* cursor, std::size_t count, v3d::brep::Values* values) {
    return std::visit([&](auto& held) -> std::expected<void, v3d::type::Failure> {
        using Element = std::decay_t<decltype(held)>::value_type;
        held.reserve(count);
        for (std::size_t entry = 0; entry < count; entry++) {
            if constexpr (std::is_same_v<Element, bool>) {
                const std::uint8_t flag = cursor->next<std::uint8_t>();
                if (flag > 1) {
                    return v3d::type::fail("a flag is neither 0 nor 1");
                }
                held.push_back(flag == 1);
            } else if constexpr (std::is_same_v<Element, std::int32_t>) {
                held.push_back(cursor->next<std::int32_t>());
            } else if constexpr (std::is_same_v<Element, float>) {
                const float value = cursor->next<float>();
                if (!std::isfinite(value)) {
                    return v3d::type::fail("a value is not finite");
                }
                held.push_back(value);
            } else if constexpr (std::is_same_v<Element, v3d::brep::weight::Influences>) {
                return v3d::type::fail("weights have no fixed size");
            } else {
                Element value(0.0F);
                if (!readVector(cursor, &value)) {
                    return v3d::type::fail("a value is not finite");
                }
                held.push_back(value);
            }
        }
        return {};
    }, *values);
}

/**
 * The numbered edges in the order BRep::numberEdges() would number them: entry i is the number
 * the mesh gives the edge that a read numbers i.
 **/
std::vector<v3d::brep::Index> readOrder(const v3d::brep::BRep& mesh) {
    std::vector<v3d::brep::Index> order;
    std::vector<bool> seen(mesh.edgeCount(), false);
    for (v3d::brep::Index id = 0; id < mesh.edgeCount(); id++) {
        if (seen[id]) {
            continue;
        }
        seen[id] = true;
        order.push_back(mesh.edge(id)->fullEdge());
        const v3d::brep::Index pair = mesh.edge(id)->pair();
        if (pair < mesh.edgeCount()) {
            seen[pair] = true;
        }
    }
    return order;
}

/**
 * Write a name: its length, then its bytes.
 **/
void putName(std::vector<std::byte>* bytes, const std::string& name) {
    put(bytes, static_cast<std::uint32_t>(name.size()));
    for (const char letter : name) {
        put(bytes, letter);
    }
}

/**
 * One attribute's blob: its domain, type and name, then its values.
 *
 * @param order the parts whose values are written, in order
 **/
Buffer encodeAttribute(std::size_t place, const v3d::brep::Layer& layer, const std::vector<v3d::brep::Index>& order) {
    Buffer buffer{ .role = attributeRole(place), .count = order.size() };
    put(&buffer.data, codeOf(DOMAINS, layer.domain));
    put(&buffer.data, codeOf(TYPES, layer.type));
    putName(&buffer.data, layer.name);
    putValues(&buffer.data, layer.values, order);
    return buffer;
}

/**
 * One blob of names: each name's length, then its bytes.
 **/
Buffer encodeNames(const std::string& role, const std::vector<std::string>& names) {
    Buffer buffer{ .role = role, .count = names.size() };
    for (const std::string& name : names) {
        putName(&buffer.data, name);
    }
    return buffer;
}

/**
 * Read a blob of names onto the end of a list.
 *
 * @param what what the names are of, which a refusal says
 **/
std::expected<void, v3d::type::Failure> decodeNames(const Blob& blob, const std::string& what, std::vector<std::string>* names) {
    Cursor cursor(blob.data);
    std::size_t left = blob.data.size();
    for (std::int64_t entry = 0; entry < blob.count; entry++) {
        if (left < sizeof(std::uint32_t)) {
            return v3d::type::fail("its " + what + " do not fill their blob exactly");
        }
        const std::uint32_t length = cursor.next<std::uint32_t>();
        left -= sizeof(std::uint32_t);
        if (length > left) {
            return v3d::type::fail("its " + what + " do not fill their blob exactly");
        }
        std::string name(length, '\0');
        for (char& letter : name) {
            letter = cursor.next<char>();
        }
        left -= length;
        names->push_back(name);
    }
    if (blob.count < 0 || left != 0) {
        return v3d::type::fail("its " + what + " do not fill their blob exactly");
    }
    return {};
}

/**
 * Add the attribute one blob holds to a mesh.
 *
 * @param version the geometry's version
 **/
std::expected<void, v3d::type::Failure> decodeAttribute(std::int64_t version, const Blob& blob, v3d::brep::BRep* mesh) {
    constexpr std::size_t HEADER = 3 * sizeof(std::uint32_t);
    if (blob.data.size() < HEADER || blob.count < 0) {
        return v3d::type::fail("an attribute's blob is too short to name it");
    }
    Cursor cursor(blob.data);
    const std::uint32_t domain = cursor.next<std::uint32_t>();
    const std::uint32_t type = cursor.next<std::uint32_t>();
    const std::uint32_t length = cursor.next<std::uint32_t>();
    // a geometry holds weights from version 4
    if (domain >= DOMAINS.size() || type >= TYPES.size() || (version < 4 && TYPES.at(type) == v3d::brep::Type::Weights)) {
        return v3d::type::fail("an attribute's domain or type is not one there is");
    }
    const std::size_t count = static_cast<std::size_t>(blob.count);
    const bool weights = TYPES.at(type) == v3d::brep::Type::Weights;
    const std::size_t size = valueSize(TYPES.at(type));
    if (length > blob.data.size() - HEADER) {
        return v3d::type::fail("an attribute does not fill its blob exactly");
    }
    const std::size_t room = blob.data.size() - HEADER - length;
    if (!weights && (count > room / size || count * size != room)) {
        return v3d::type::fail("an attribute does not fill its blob exactly");
    }
    std::string name(length, '\0');
    for (char& letter : name) {
        letter = cursor.next<char>();
    }
    v3d::brep::Attributes& attributes = mesh->attributes();
    if (attributes.find(name) != nullptr) {
        return v3d::type::fail("two attributes are named " + name);
    }
    v3d::brep::Values values = v3d::brep::Attributes::zeros(TYPES.at(type), 0);
    const std::expected<void, v3d::type::Failure> read = weights
        ? readWeights(&cursor, count, room).transform([&values](v3d::brep::Values&& lists) { values = std::move(lists); })
        : readValues(&cursor, count, &values);
    if (!read) {
        return v3d::type::fail("attribute " + name + ": " + read.error().reason);
    }
    const std::expected<v3d::brep::Layer*, v3d::type::Failure> added = attributes.add(name, DOMAINS.at(domain), TYPES.at(type), 0);
    if (!added) {
        return std::unexpected(added.error());
    }
    (*added)->values = std::move(values);
    return {};
}

/**
 * The material each slot has, from a mesh's payload.
 **/
std::expected<scene::item::Mesh::Mapping, v3d::type::Failure> readMaterials(const boost::json::value& value, const v3d::brep::BRep& geometry,
    const Records& records) {
    if (!value.is_object()) {
        return v3d::type::fail("its materials are not an object");
    }
    scene::item::Mesh::Mapping materials;
    for (const auto& [key, held] : value.as_object()) {
        const std::string slot(key);
        if (std::ranges::find(geometry.slots(), slot) == geometry.slots().end()) {
            return v3d::type::fail("its geometry has no material slot " + slot);
        }
        const std::optional<v3d::material::Id> id = v3d::material::Id::parse(std::string(word(held)));
        if (!id || !records.holds(*id)) {
            return v3d::type::fail("the material of its slot " + slot + " is not one the document holds");
        }
        materials[slot] = *id;
    }
    return materials;
}

/**
 * How many attributes a geometry's blobs hold, or why they are not the blobs its version defines.
 **/
std::expected<std::size_t, v3d::type::Failure> attributeCount(std::int64_t version, const Blobs& blobs) {
    if (!blobs.contains("vertices") || !blobs.contains("edges") || !blobs.contains("faces")) {
        return v3d::type::fail("it does not have its vertices, edges and faces");
    }
    // a geometry has its weight groups from version 4, its slots from version 3, and its
    // attributes, in their order, from version 2
    const std::size_t fixed = 3 + (version >= 3 ? 1U : 0U) + (version >= 4 ? 1U : 0U);
    if (version >= 3 && !blobs.contains("slots")) {
        return v3d::type::fail("it does not have its slots");
    }
    if (version >= 4 && !blobs.contains("groups")) {
        return v3d::type::fail("it does not have its weight groups");
    }
    const std::size_t attributes = blobs.size() - fixed;
    for (std::size_t place = 0; place < attributes; place++) {
        if (version < 2 || !blobs.contains(attributeRole(place))) {
            return v3d::type::fail("it has blobs its version does not define");
        }
    }
    return attributes;
}

};  // namespace

/**
 **/
std::vector<Buffer> MeshCodec::encode(const v3d::brep::BRep& mesh) {
    Buffer vertices{ .role = "vertices", .count = mesh.vertexCount() };
    for (v3d::brep::Index id = 0; id < mesh.vertexCount(); id++) {
        put(&vertices.data, mesh.vertex(id)->point());
    }
    Buffer edges{ .role = "edges", .count = mesh.edgeCount() };
    for (v3d::brep::Index id = 0; id < mesh.edgeCount(); id++) {
        const v3d::brep::HalfEdge* edge = mesh.edge(id);
        put(&edges.data, edge->vertex());
        put(&edges.data, edge->face());
        put(&edges.data, edge->pair());
        put(&edges.data, edge->next());
    }
    Buffer faces{ .role = "faces", .count = mesh.faceCount() };
    for (v3d::brep::Index id = 0; id < mesh.faceCount(); id++) {
        const v3d::brep::Face* face = mesh.face(id);
        put(&faces.data, face->normal());
        put(&faces.data, face->edge());
    }
    std::vector<Buffer> buffers = { vertices, edges, faces };

    // an attribute's values are written for the parts as a read numbers them
    const auto identity = [](std::size_t count) {
        std::vector<v3d::brep::Index> order(count);
        std::iota(order.begin(), order.end(), v3d::brep::Index{ 0 });
        return order;
    };
    const v3d::brep::Attributes::Counts counts = mesh.counts();
    const std::vector<v3d::brep::Index> numbered = readOrder(mesh);
    std::size_t place = 0;
    for (const v3d::brep::Layer& layer : mesh.attributes().layers()) {
        buffers.push_back(encodeAttribute(place++, layer,
            layer.domain == v3d::brep::Domain::Edge ? numbered : identity(counts.at(static_cast<std::size_t>(layer.domain)))));
    }
    buffers.push_back(encodeNames("slots", mesh.slots()));
    buffers.push_back(encodeNames("groups", mesh.groups()));
    return buffers;
}

/**
 **/
std::expected<void, v3d::type::Failure> MeshCodec::decode(std::int64_t version, const Blobs& blobs, v3d::brep::BRep* mesh) {
    const std::expected<std::size_t, v3d::type::Failure> attributes = attributeCount(version, blobs);
    if (!attributes) {
        return std::unexpected(attributes.error());
    }
    const Blob& vertices = blobs.at("vertices");
    const Blob& edges = blobs.at("edges");
    const Blob& faces = blobs.at("faces");
    const std::expected<void, v3d::type::Failure> fits = sized(vertices, VERTEX_SIZE, "vertices")
        .and_then([&]() { return sized(edges, EDGE_SIZE, "edges"); })
        .and_then([&]() { return sized(faces, FACE_SIZE, "faces"); });
    if (!fits) {
        return fits;
    }

    Cursor points(vertices.data);
    for (std::int64_t entry = 0; entry < vertices.count; entry++) {
        const glm::vec3 point = points.vector();
        if (!finite(point)) {
            return v3d::type::fail("a vertex is not a finite point");
        }
        mesh->addVertex(v3d::brep::Vertex(point));
    }
    Cursor halves(edges.data);
    for (std::int64_t entry = 0; entry < edges.count; entry++) {
        v3d::brep::HalfEdge edge;
        edge.vertex(halves.next<std::uint32_t>());
        edge.face(halves.next<std::uint32_t>());
        edge.pair(halves.next<std::uint32_t>());
        edge.next(halves.next<std::uint32_t>());
        mesh->addEdge(edge);
    }
    Cursor loops(faces.data);
    for (std::int64_t entry = 0; entry < faces.count; entry++) {
        const glm::vec3 normal = loops.vector();
        const std::uint32_t first = loops.next<std::uint32_t>();
        if (!finite(normal)) {
            return v3d::type::fail("a face's normal is not finite");
        }
        mesh->addFace(v3d::brep::Face(normal, first));
    }

    // the blobs hold no edge numbers, so the pairs give them
    mesh->numberEdges();

    for (std::size_t place = 0; place < *attributes; place++) {
        if (auto added = decodeAttribute(version, blobs.at(attributeRole(place)), mesh); !added) {
            return added;
        }
    }
    if (version >= 3) {
        if (auto named = decodeNames(blobs.at("slots"), "slots", &mesh->slots()); !named) {
            return named;
        }
    }
    if (version >= 4) {
        if (auto named = decodeNames(blobs.at("groups"), "weight groups", &mesh->groups()); !named) {
            return named;
        }
    }

    // a reference out of range would make the wireframe and the picker index past the end of
    // the mesh, so it is refused here rather than found by whatever reads it first
    return mesh->validate();
}

/**
 **/
scene::item::Item::Kind MeshCodec::kind() const noexcept {
    return scene::item::Item::Kind::Mesh;
}

/**
 **/
std::string_view MeshCodec::name() const noexcept {
    return "mesh";
}

/**
 **/
std::int64_t MeshCodec::version() const noexcept {
    return VERSION;
}

/**
 **/
bool MeshCodec::buffered() const noexcept {
    // a row at version 1 holds its geometry's blobs
    return true;
}

/**
 **/
boost::json::object MeshCodec::payload(const scene::item::Item& item, const Records& records) const {
    boost::json::object payload;
    const scene::item::Mesh& mesh = static_cast<const scene::item::Mesh&>(item);
    payload["geometry"] = records.idOf(*mesh.geometry());
    // an entry that names no slot or no material of the document's says nothing, and would not read
    boost::json::object materials;
    for (const std::string& slot : mesh.geometry()->slots()) {
        if (const v3d::material::Id id = mesh.material(slot); records.holds(id)) {
            materials[slot] = id.text();
        }
    }
    payload["materials"] = materials;
    return payload;
}

/**
 **/
Decoded MeshCodec::read(std::int64_t version, const boost::json::object& payload, const Blobs& blobs, const Records& records) const {
    if (version == 1) {
        const boost::shared_ptr<v3d::brep::BRep> geometry = boost::make_shared<v3d::brep::BRep>();
        return exactly(payload, {}).and_then([&]() { return decode(1, blobs, geometry.get()); })
            .transform([&]() -> boost::shared_ptr<scene::item::Item> { return boost::make_shared<scene::item::Mesh>(geometry); });
    }
    auto fields = version == 2 ? exactly(payload, { "geometry" }) : exactly(payload, { "geometry", "materials" });
    if (!fields) {
        return std::unexpected(std::move(fields.error()));
    }
    if (!blobs.empty()) {
        return v3d::type::fail("it has blobs its version does not define");
    }
    const boost::json::value& id = payload.at("geometry");
    const boost::shared_ptr<v3d::brep::BRep> geometry = id.is_int64() ? records.geometry(id.get_int64()) : boost::shared_ptr<v3d::brep::BRep>();
    if (!geometry) {
        return v3d::type::fail("its geometry is not one the document holds");
    }
    boost::shared_ptr<scene::item::Mesh> mesh = boost::make_shared<scene::item::Mesh>(geometry);
    if (version >= 3) {
        const std::expected<scene::item::Mesh::Mapping, v3d::type::Failure> materials = readMaterials(payload.at("materials"), *geometry, records);
        if (!materials) {
            return std::unexpected(materials.error());
        }
        mesh->materials(*materials);
    }
    return mesh;
}

};  // namespace v3d::editor::store::codec
