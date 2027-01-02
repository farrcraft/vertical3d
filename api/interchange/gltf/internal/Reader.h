/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/type/Failure.h>
#include <api/type/Transform.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "ConstraintReader.h"
#include "Figures.h"
#include "Materials.h"
#include "SkinReader.h"

#include <boost/filesystem/path.hpp>
#include <glm/vec3.hpp>

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones.
#include <cgltf.h>  // NOLINT(build/include_order)

namespace v3d::interchange::gltf::internal {

/**
 * Fills a scene from a file cgltf has parsed, loaded and validated.
 **/
class Reader final {
 public:
    /**
     * @param path the file, whose directory its images' paths are relative to
     **/
    Reader(const cgltf_data& data, const std::string& path);

    /**
     * @param materialx the directory of MaterialX's standard libraries
     * @return the scene, or why not: a cut-out figure or a constraint of the file is broken
     **/
    interchange::Read read(const boost::filesystem::path& materialx);

 private:
    static const cgltf_accessor* positionsOf(const cgltf_primitive& primitive);

    static std::string nameOf(const char* name);

    /**
     * A node's placement, from its matrix when it has one.
     **/
    static v3d::type::Transform placementOf(const cgltf_node& node);

    /**
     * The triangles of one primitive as indices into its own points, counter-clockwise as glTF
     * winds them. A strip turns every other triangle round, and a fan shares its first point.
     **/
    static std::vector<std::uint32_t> triangleIndices(const cgltf_primitive& primitive, cgltf_size count);

    /**
     * The nodes the walk starts from: the scene the file names, or its first, or every root
     * when it has none.
     **/
    std::vector<const cgltf_node*> roots() const;

    /**
     * Add a node and everything beneath it, parents first. A node met a second time, which only
     * a malformed file can do, is not added again.
     **/
    void addTree(const cgltf_node& root);

    /**
     * Take a node the writer added back out of the scene. One that holds the mesh and the skin of
     * another gives it both, and one that is only a parent leaves its children where it stood.
     *
     * @return whether the node is one of those, and so is not a node of the scene
     **/
    bool fold(const cgltf_node& source);

    /**
     * Give a node of the scene the mesh of one of the file, with its weights and its skin.
     *
     * @param index the index the node has in the scene
     **/
    void hold(const cgltf_node& source, std::size_t index, Node* node);

    std::size_t addNode(const cgltf_node& source, std::optional<std::size_t> parent);

    /**
     * @return whether a node is seen: false when its KHR_node_visibility says it is not, and
     *         true otherwise
     **/
    static bool visibleOf(const cgltf_node& source);

    /**
     * What a mesh's primitives held, kept until the last is read. uneven names an attribute some
     * of its points have and others do not, which happens when one primitive has it and another
     * does not. unread names what the scene holds nothing for, such as TANGENT. slots is the slot
     * of each material the primitives name, by the material's index, and faces how many the mesh
     * has so far. tinted says that a primitive with a material has COLOR_0, and derived that its
     * tangents are the writer's own. bent holds the index of each target that moves normals.
     **/
    struct Tally {
        std::set<std::string> uneven;
        std::set<std::string> unread;
        std::map<std::size_t, std::int32_t> slots;
        std::set<std::size_t> bent;
        std::size_t faces = 0;
        bool tinted = false;
        bool derived = false;
    };

    std::size_t mesh(const cgltf_mesh& source);

    void addPrimitive(const cgltf_primitive& primitive, Mesh* mesh, Tally* tally);

    /**
     * Add the offsets of a primitive's morph targets to its mesh's, which are made before the first
     * primitive is read. A point a target says nothing of does not move.
     *
     * @param count how many points the primitive has
     **/
    static void addTargets(const cgltf_primitive& primitive, cgltf_size count, Mesh* mesh, Tally* tally);

    /**
     * Read an accessor's offsets onto the end of a list, or as many of zero when there is none.
     **/
    static void appendOffsets(const cgltf_accessor* accessor, cgltf_size count, std::vector<glm::vec3>* offsets);

    /**
     * @return a node's weights at rest: its own, or else its mesh's, or none when neither has any
     **/
    static std::vector<float> weightsOf(const cgltf_node& source);

    /**
     * Put the faces of a primitive in the slot of its material, which is made when the primitive
     * is the first of its mesh to name it.
     **/
    void addSlots(const cgltf_primitive& primitive, Tally* tally, Mesh* mesh) const;

    /**
     * Add one of a primitive's attributes to the values its mesh holds for its earlier
     * primitives' points. NORMAL, each TEXCOORD_n and each COLOR_n are read, with v turned to
     * run up from the bottom left and a colour without alpha made opaque.
     *
     * @param count how many points the primitive has
     * @param base how many points its mesh held before it
     **/
    static void addAttribute(const cgltf_attribute& source, cgltf_size count, std::size_t base, Mesh* mesh, Tally* tally);

    /**
     * Add a primitive's values to the attribute of a name in a list, which is made when the
     * primitive is its mesh's first.
     **/
    template <typename T, typename Convert>
    static void addToSet(const cgltf_attribute& source, cgltf_size count, std::size_t base, std::vector<mesh::Attribute<T>>* sets,
        Tally* tally, Convert convert);

    /**
     * Add a primitive's values to the attribute of a name in a mesh's others, which is made when
     * the primitive is its mesh's first, as floats of the accessor's width.
     **/
    static void addOther(const cgltf_attribute& source, cgltf_size count, std::size_t base, Mesh* mesh, Tally* tally);

    /**
     * Read an accessor's values onto the end of an attribute, each by convert.
     *
     * @return false, adding nothing, when the attribute does not hold one value for each point
     *         before the primitive, or the accessor does not hold one for each of its points
     **/
    template <typename T, typename Convert>
    static bool append(const cgltf_accessor& accessor, cgltf_size count, std::size_t base, mesh::Attribute<T>* attribute, Convert convert);

    std::size_t camera(const cgltf_camera& source);

    std::size_t light(const cgltf_light& source);

    /**
     * Read the animations: the keys of the scene's own timeline, and a clip for each. In a file the
     * writer made, one with no name is the timeline's and any other a clip. In any other file every
     * animation is a clip, and the timeline plays them all.
     *
     * @return nothing, or why not: a constraint slides through an animation that keys no joint
     **/
    std::expected<void, v3d::type::Failure> addAnimations();

    /**
     * @return how many floats a value of an attribute holds
     **/
    template <typename T>
    static constexpr cgltf_size widthOf() {
        if constexpr (std::is_same_v<T, float>) {
            return 1;
        } else {
            return T::length();
        }
    }

    const cgltf_data& data_;
    std::string path_;
    Figures figures_;
    Materials materials_;
    SkinReader skins_;
    ConstraintReader constraints_;
    Scene scene_;
    std::vector<std::string> notes_;
    std::unordered_map<const cgltf_node*, std::size_t> nodes_;
    std::unordered_map<const cgltf_mesh*, std::size_t> meshes_;
    std::unordered_map<const cgltf_camera*, std::size_t> cameras_;
    std::unordered_map<const cgltf_light*, std::size_t> lights_;
};

};  // namespace v3d::interchange::gltf::internal
