/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json.hpp>

namespace v3d::interchange::gltf::internal {

/**
 * Makes a glTF 2.0 document of a scene, with the one buffer its accessors read, as gltf::write()
 * describes. A writer runs once.
 **/
class Writer final {
 public:
    explicit Writer(const Scene& scene);

    /**
     * Make the document. Its one buffer names no file, and holds bytes() bytes.
     **/
    void run();

    /**
     * @return the document, whose buffer has no uri, so a .glb holds it as it is
     **/
    boost::json::object& document();

    /**
     * @return the buffer's bytes, a multiple of four long
     **/
    const std::string& bytes() const;

    /**
     * @return what the scene held that glTF cannot, one line each
     **/
    const std::vector<std::string>& notes() const;

 private:
    /**
     * glTF gives a point or spot light in candela and a distant one in lux, each the editor's
     * watts per steradian or per square metre times the luminous efficacy of light at 555
     * nanometres.
     **/
    static constexpr float LUMENS_PER_WATT = 683.0F;

    /**
     * Where a channel of a camera's or light's property points, and which of the channel's
     * numbers it takes, from the first.
     **/
    struct Pointer {
        std::string path;
        std::size_t first;
        std::size_t width;
        float factor;
    };

    /**
     * One attribute of a glTF primitive: its name, how many numbers each value has, and the
     * numbers of each corner's value, one corner after another.
     **/
    struct Column {
        std::string name;
        std::size_t width = 0;
        std::vector<float> numbers;
    };

    /**
     * Append bytes to the buffer, at a multiple of four, as a view of their own.
     *
     * @param target the kind of data the view holds, as glTF numbers it, when it is a mesh's
     * @return the view's index
     **/
    std::size_t addView(std::string_view data, std::optional<std::int64_t> target);

    /**
     * Add an accessor of floats, width to an element.
     *
     * @param bounds whether to give the least and greatest of each number, which a position
     *        and an animation's times require
     * @return the accessor's index
     **/
    std::size_t addFloats(const std::vector<float>& values, std::size_t width, std::optional<std::int64_t> target, bool bounds);

    std::size_t addIndices(const std::vector<std::uint32_t>& indices);

    void addNodes();

    /**
     * @return a node as glTF holds it, without its children
     **/
    boost::json::object nodeOf(const Node& node);

    /**
     * @return the index of the glTF mesh, or none when the mesh has no face to write
     **/
    std::optional<std::size_t> addMesh(const Mesh& mesh);

    /**
     * Give each corner the value of its part for each attribute of a mesh, positions and
     * normals first, and note each attribute that is left out.
     *
     * @param faceOf the face of each corner
     **/
    std::vector<Column> columnsOf(const Mesh& mesh, const std::vector<std::size_t>& faceOf);

    /**
     * Add a column of an attribute's values at the corners, each converted, or note that it is
     * left out when it does not hold one value for each part.
     **/
    template <typename T, typename Convert>
    void addColumn(const Mesh& mesh, const std::vector<std::size_t>& faceOf, const std::string& name, const mesh::Attribute<T>& attribute,
        Convert convert, std::vector<Column>* columns);

    /**
     * @return each face's own normal at each of its corners
     **/
    static Column flatNormals(const Mesh& mesh);

    /**
     * Number each different set of a corner's values once, in the order the corners first hold
     * it, and give each column's numbers for each set.
     *
     * @return the number of each corner's set
     **/
    static std::vector<std::uint32_t> rowsOf(const std::vector<Column>& columns, std::size_t corners, std::vector<std::vector<float>>* streams);

    /**
     * Cut each face into triangles of its corners' rows, and note faces of fewer than three
     * corners.
     **/
    std::vector<std::uint32_t> trianglesOf(const Mesh& mesh, const std::vector<std::size_t>& startOf, const std::vector<std::uint32_t>& rowOf);

    void addCameras();

    void addLights();

    void addAnimation();

    /**
     * Where a channel's numbers go when it keys a camera or a light, or nothing when the node
     * has no camera or light that holds the property.
     **/
    std::vector<Pointer> pointersOf(const Channel& channel) const;

    /**
     * @return where a channel of a camera's property goes, or nothing when the camera has no
     *         such property
     **/
    static std::vector<Pointer> lensPointersOf(Channel::Path path, const Camera& camera, std::size_t index);

    /**
     * @return where a channel of a light's property goes, or nothing when the light has no such
     *         property
     **/
    static std::vector<Pointer> emissionPointersOf(Channel::Path path, const Light& light, std::size_t index);

    /**
     * Add one sampler of a channel's keys, from its first number for width numbers, each times
     * factor.
     *
     * @return the sampler's index in samplers
     **/
    std::size_t addSampler(const Channel& channel, std::size_t times, std::size_t first, std::size_t width, float factor,
        boost::json::array* samplers);

    void use(std::string_view extension);

    const Scene& scene_;
    boost::json::object document_;
    std::string bytes_;
    std::vector<std::string> notes_;
    std::vector<std::optional<std::size_t>> meshes_;
};

};  // namespace v3d::interchange::gltf::internal
