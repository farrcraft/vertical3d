/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Channel.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/type/Transform.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Figures.h"
#include "Materials.h"
#include "SkinReader.h"

#include <boost/filesystem/path.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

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
     * @return the scene, or why not: a cut-out figure of the file is broken
     **/
    interchange::Read read(const boost::filesystem::path& materialx);

 private:
    /**
     * glTF gives a point or spot light in candela and a distant one in lux. Dividing by the
     * luminous efficacy of light at 555 nanometres gives watts per steradian or per square metre.
     **/
    static constexpr float LUMENS_PER_WATT = 683.0F;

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

    void addAnimation(const cgltf_animation& animation);

    /**
     * Read the keyed weights of a node's targets. Those of a node that has some already are left
     * out, and so are keys with no weight for each target, each with a note.
     **/
    void addWeightKeys(const cgltf_animation_sampler& sampler, std::size_t node);

    /**
     * @return the node whose weights a pointer keys, all of them together, or nothing when it keys
     *         anything else
     **/
    std::optional<std::size_t> weighedBy(std::string_view pointer) const;

    static Channel::Interpolation interpolationOf(const cgltf_animation_sampler& sampler);

    /**
     * The keys of width of the numbers of one part of a node, from first, which a channel through
     * KHR_animation_pointer gives, before they join the part's channel. Each key's value holds
     * them from x.
     **/
    struct Pointed {
        std::size_t node;
        Channel::Path path;
        std::size_t first;
        std::size_t width;
        Channel keys;
    };

    /**
     * What a KHR_animation_pointer keys: a node's placement, or one of a camera's or a light's
     * properties, as the part of every node that names it, from its first number for width
     * numbers, each times factor.
     **/
    struct Target {
        std::vector<std::size_t> nodes;
        Channel::Path path;
        std::size_t first;
        std::size_t width;
        float factor;
    };

    /**
     * @return the JSON pointer a channel keys through KHR_animation_pointer, or nothing when it
     *         names none
     **/
    static std::optional<std::string> pointerOf(const cgltf_animation_channel& channel);

    /**
     * @return the whole number a part of a pointer spells, or nothing when it spells none
     **/
    static std::optional<std::size_t> indexOf(std::string_view text);

    /**
     * @return what a pointer keys, or nothing when it is no part of the scene
     **/
    std::optional<Target> targetOf(std::string_view pointer) const;

    /**
     * @param parts the parts of a pointer after "nodes": the node's index and its property
     **/
    std::optional<Target> nodeTarget(std::span<const std::string_view> parts) const;

    /**
     * @param parts the parts of a pointer after "cameras": the camera's index, its projection
     *        and its property
     **/
    std::optional<Target> cameraTarget(std::span<const std::string_view> parts) const;

    /**
     * @param parts the parts of a pointer after the lights of KHR_lights_punctual: the light's
     *        index and its property
     **/
    std::optional<Target> lightTarget(std::span<const std::string_view> parts) const;

    /**
     * Read the keys of a channel that KHR_animation_pointer targets, for the part of each node
     * the pointer names.
     **/
    void addPointer(const cgltf_animation_channel& channel, std::string_view pointer);

    /**
     * Join the numbers of each part that pointers key into one channel for the part. A number no
     * pointer keys holds its value at rest.
     **/
    void joinPointers();

    /**
     * Put the numbers a pointer keys into the channel of its part, from its first number on.
     **/
    static void place(const Pointed& part, Channel* channel);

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

    /**
     * The value at rest of a camera's or light's part of a node.
     **/
    glm::vec4 restOf(std::size_t node, Channel::Path path) const;

    /**
     * A cubic spline sampler stores three values a key: the tangent in, the value and the
     * tangent out.
     *
     * @param width how many numbers each value has, from x
     **/
    static void readKeys(const cgltf_animation_sampler& sampler, cgltf_size width, Channel* channel);

    const cgltf_data& data_;
    std::string path_;
    Figures figures_;
    Materials materials_;
    SkinReader skins_;
    Scene scene_;
    std::vector<std::string> notes_;
    std::unordered_map<const cgltf_node*, std::size_t> nodes_;
    std::unordered_map<const cgltf_mesh*, std::size_t> meshes_;
    std::unordered_map<const cgltf_camera*, std::size_t> cameras_;
    std::unordered_map<const cgltf_light*, std::size_t> lights_;
    std::set<std::pair<std::size_t, Channel::Path>> keyed_;
    std::vector<Pointed> pointed_;
};

};  // namespace v3d::interchange::gltf::internal
