/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Attribute.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/Scene.h>
#include <api/type/Transform.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones.
#include <cgltf.h>  // NOLINT(build/include_order)

namespace v3d::interchange::internal {

/**
 * Fills a scene from a file cgltf has parsed, loaded and validated.
 **/
class Reader final {
 public:
    explicit Reader(const cgltf_data& data);

    Imported read();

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

    std::size_t addNode(const cgltf_node& source, std::optional<std::size_t> parent);

    /**
     * @return whether a node is seen: false when its KHR_node_visibility says it is not, and
     *         true otherwise
     **/
    static bool visibleOf(const cgltf_node& source);

    /**
     * What a mesh's primitives held that is left out. uneven names an attribute some of its
     * points have and others do not, which happens when one primitive has it and another does
     * not. unread names what the scene holds nothing for, such as TANGENT.
     **/
    struct Dropped {
        std::set<std::string> uneven;
        std::set<std::string> unread;
    };

    std::size_t mesh(const cgltf_mesh& source);

    void addPrimitive(const cgltf_primitive& primitive, Mesh* mesh, Dropped* dropped);

    /**
     * Add one of a primitive's attributes to the values its mesh holds for its earlier
     * primitives' points. NORMAL, each TEXCOORD_n and each COLOR_n are read, with v turned to
     * run up from the bottom left and a colour without alpha made opaque.
     *
     * @param count how many points the primitive has
     * @param base how many points its mesh held before it
     **/
    static void addAttribute(const cgltf_attribute& source, cgltf_size count, std::size_t base, Mesh* mesh, Dropped* dropped);

    /**
     * Add a primitive's values to the attribute of a name in a list, which is made when the
     * primitive is its mesh's first.
     **/
    template <typename T, typename Convert>
    static void addToSet(const cgltf_attribute& source, cgltf_size count, std::size_t base, std::vector<Attribute<T>>* sets,
        Dropped* dropped, Convert convert);

    /**
     * Read an accessor's values onto the end of an attribute, each by convert.
     *
     * @return false, adding nothing, when the attribute does not hold one value for each point
     *         before the primitive, or the accessor does not hold one for each of its points
     **/
    template <typename T, typename Convert>
    static bool append(const cgltf_accessor& accessor, cgltf_size count, std::size_t base, Attribute<T>* attribute, Convert convert);

    std::size_t camera(const cgltf_camera& source);

    std::size_t light(const cgltf_light& source);

    void addAnimation(const cgltf_animation& animation);

    /**
     * A cubic spline sampler stores three values a key: the tangent in, the value and the
     * tangent out.
     **/
    static void readKeys(const cgltf_animation_sampler& sampler, Channel* channel);

    const cgltf_data& data_;
    Scene scene_;
    std::vector<std::string> notes_;
    std::unordered_map<const cgltf_node*, std::size_t> nodes_;
    std::unordered_map<const cgltf_mesh*, std::size_t> meshes_;
    std::unordered_map<const cgltf_camera*, std::size_t> cameras_;
    std::unordered_map<const cgltf_light*, std::size_t> lights_;
    std::set<std::pair<std::size_t, Channel::Path>> keyed_;
};

};  // namespace v3d::interchange::internal
