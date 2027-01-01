/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Image.h>
#include <api/interchange/Light.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/Node.h>
#include <api/interchange/rig/write/Buffer.h>
#include <api/interchange/Scene.h>
#include <api/interchange/WeightKeys.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Looks.h"
#include "SkinWriter.h"

#include <boost/json.hpp>

namespace v3d::interchange::gltf::internal {

/**
 * Makes a glTF 2.0 document of a scene, with the one buffer its accessors read, as gltf::write()
 * describes. A writer runs once.
 **/
class Writer final {
 public:
    Writer(const Scene& scene, const MaterialTools& tools);

    /**
     * Make the document. Its one buffer names no file, and holds bytes() bytes.
     *
     * @param folder the relative URI of the directory images() are to be written in, or empty to
     *        hold them in the buffer
     **/
    void run(const std::string& folder);

    /**
     * @return the images the document's materials read, each by a name of its own
     **/
    const std::vector<Image>& images() const;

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
     * numbers of each corner's value, one corner after another. target is the index of the morph
     * target it is an attribute of, or nothing for one of the primitive's own.
     **/
    struct Column {
        std::string name;
        std::size_t width = 0;
        std::vector<float> numbers;
        std::optional<std::size_t> target {};
    };

    /** Triangles, each of three of a mesh's corners. **/
    using Triangles = std::vector<std::array<std::size_t, 3>>;

    /**
     * Make a node of each of the scene's, and give the skins to those that wear them.
     **/
    void addNodes();

    /**
     * Add the scene's cut-out figures to its nodes.
     *
     * @param textures by figure, and by image of its rig: the image's texture
     **/
    void addFigures(const std::vector<std::vector<std::size_t>>& textures);

    /**
     * Put the nodes in the document, under its one scene.
     **/
    void addScene();

    /**
     * @return a node as glTF holds it, without its children
     **/
    boost::json::object nodeOf(const Node& node);

    /**
     * @param index the mesh's index in the scene
     * @return the index of the glTF mesh, or none when the mesh has no face to write
     **/
    std::optional<std::size_t> addMesh(std::size_t index);

    /**
     * Give each corner the value of its part for each attribute of a mesh, positions and
     * normals first, and note each attribute that is left out.
     *
     * @param faceOf the face of each corner
     **/
    std::vector<Column> columnsOf(const Mesh& mesh, const std::vector<std::size_t>& faceOf);

    /**
     * The corners of a mesh's faces that one primitive holds, by the faces: those of one slot, or
     * of every slot with no material.
     **/
    struct Part {
        std::optional<std::size_t> material {};
        std::vector<std::size_t> faces {};
    };

    /**
     * @return the parts of a mesh, by their slots, with the faces that wear no material last
     **/
    std::vector<Part> split(const Mesh& mesh) const;

    /**
     * Whether a mesh's colours are COLOR_n, which glTF multiplies a base colour by: when no part of
     * it wears a material that reads another. A mesh whose colours are not has a note.
     **/
    bool coloured(const Mesh& mesh);

    /**
     * @return the primitive of a part of a mesh
     **/
    boost::json::object primitiveOf(const Mesh& mesh, const Part& part, std::vector<Column> columns, const std::vector<std::size_t>& startOf);

    void addImages(const std::string& folder);

    /**
     * Add a column of an attribute's values at the corners, each converted, or note that it is
     * left out when it does not hold one value for each part.
     **/
    template <typename T, typename Convert>
    void addColumn(const Mesh& mesh, const std::vector<std::size_t>& faceOf, const std::string& name, const mesh::Attribute<T>& attribute,
        Convert convert, std::vector<Column>* columns);

    /**
     * Add the columns of a mesh's targets, whose offsets are POSITION and NORMAL. Every target has
     * normals when any has, or when the mesh is lit flat and its faces turn. A target that does not
     * hold one offset for each point moves nothing, with a note.
     *
     * @param columns the mesh's own columns, positions and normals first
     **/
    void addTargets(const Mesh& mesh, const std::vector<std::size_t>& faceOf, std::vector<Column>* columns);

    /**
     * @return how far a target turns the normal of each corner
     **/
    static std::vector<float> turned(const Mesh& mesh, const mesh::Target& target, const std::vector<std::size_t>& faceOf, const Column& normals);

    /**
     * @return a node's weights, one for each target of its mesh, which are zeros when it gives none
     **/
    std::vector<float> weightsOf(const Node& node) const;

    /**
     * Give a glTF mesh the names of a mesh's targets, and the weights of the first node that holds
     * it. A tool that does not read a node's own weights shows the mesh by these.
     **/
    void nameTargets(std::size_t mesh, boost::json::object* written);

    /**
     * @return each face's own normal at each of its corners
     **/
    static Column flatNormals(const Mesh& mesh);

    /**
     * Number each different set of a corner's values once, in the order the corners first hold
     * it, and give each column's numbers for each set.
     *
     * @param corners the corners numbered
     * @return the number of each corner's set, by the corner, and zero for one that is not numbered
     **/
    static std::vector<std::uint32_t> rowsOf(const std::vector<Column>& columns, const std::vector<std::size_t>& corners, std::vector<std::vector<float>>* streams);

    /**
     * Cut each face of a part into triangles of the mesh's corners, and note faces of fewer than
     * three corners.
     **/
    Triangles trianglesOf(const Mesh& mesh, const Part& part, const std::vector<std::size_t>& startOf);

    /**
     * Add a column of zero for each UV set a mesh's materials read and it does not have, with a
     * note. A texture reads zero there.
     **/
    void addMissingUvs(const Mesh& mesh, std::vector<Column>* columns);

    /**
     * @return the tangents of some triangles, along the UVs of a set
     **/
    static Column tangents(const std::vector<Column>& columns, const Triangles& triangles, std::size_t set);

    void addCameras();

    void addLights();

    /**
     * Add an animation of some keys.
     *
     * @param clip the name of the clip they are of, or empty for the scene's own timeline, whose
     *        animation has no name
     **/
    void addAnimation(const std::string& clip, const std::vector<Channel>& keyed, const std::vector<WeightKeys>& weightKeys);

    /**
     * Add a channel for the keyed weights of each node.
     *
     * @param where what a note says of the clip they are in
     **/
    void addWeightKeys(const std::vector<WeightKeys>& weightKeys, const std::string& where, boost::json::array* samplers, boost::json::array* channels);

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
    Looks looks_;
    boost::json::object document_;
    boost::json::array nodes_;
    boost::json::array roots_;  /**< the nodes at the top of the scene **/
    rig::write::Buffer buffer_;
    SkinWriter skins_;
    std::vector<std::string> notes_;
    std::vector<std::optional<std::size_t>> meshes_;
    std::vector<std::vector<float>> meshWeights_;
};

};  // namespace v3d::interchange::gltf::internal
