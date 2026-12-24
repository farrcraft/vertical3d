/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "Index.h"
#include "Layer.h"


namespace v3d::brep {

/**
 * The named attributes of a mesh.
 *
 * Each attribute has a name of its own across every domain, as an attribute does in Blender, and
 * one value for each part of its domain. The attributes keep the order they were added in, which
 * is the order a writer numbers them in. A part added to the mesh gives every attribute on its
 * domain the type's zero: false, 0, a vector of zeros, or an empty list.
 **/
class Attributes final {
 public:
    /**
     * The names of the attributes whose meaning brep defines.
     *
     * SHARP is a Bool on edges: a sharp edge splits the normals of the faces either side of it.
     * FLAT is a Bool on faces: a flat face is lit by its own normal at every corner. A mesh with
     * no FLAT attribute has every face flat. EDGE_CREASE is a Float on edges and POINT_CREASE one
     * on points, each a sharpness from 0 to 10, where 10 is infinitely sharp. CUSTOM_NORMAL is a
     * Float2 on corners. It holds a normal set on a corner in place of the one the corner
     * derives, as two numbers relative to the corners it is averaged with. (0, 0) is the derived
     * normal. UV names the first texture coordinate set and COLOR the first colour; a reader
     * names further sets after its file. MATERIAL is an Int on faces, the number of the material
     * slot each face is in, as BRep::slots() lists them. WEIGHTS is a Weights on points, the
     * weight groups each point is in, as BRep::groups() lists them. It is the only name a Weights
     * may have, so a mesh has one set of weights.
     **/
    static constexpr std::string_view SHARP = "sharp";
    static constexpr std::string_view FLAT = "flat";
    static constexpr std::string_view EDGE_CREASE = "crease";
    static constexpr std::string_view POINT_CREASE = "point_crease";
    static constexpr std::string_view CUSTOM_NORMAL = "custom_normal";
    static constexpr std::string_view UV = "uv";
    static constexpr std::string_view COLOR = "color";
    static constexpr std::string_view MATERIAL = "material";
    static constexpr std::string_view WEIGHTS = "weights";

    /**
     * How many parts each domain has, indexed by Domain.
     **/
    using Counts = std::array<std::size_t, 4>;

    bool operator==(const Attributes& other) const = default;

    /**
     * Every attribute, in the order added.
     **/
    const std::vector<Layer>& layers() const noexcept;

    /**
     * @return the attribute of a name, or null when there is none
     **/
    const Layer* find(std::string_view name) const;
    Layer* find(std::string_view name);

    /**
     * @return the first attribute of a type on a domain, or null when there is none
     **/
    const Layer* first(Domain domain, Type type) const;

    /**
     * The values of an attribute as the element type they are held in, such as glm::vec2 for a
     * Uv or a Float2, bool for a Bool and weight::Influences for a Weights.
     *
     * @return null when there is no attribute of the name, or its values are not of T
     **/
    template <typename T>
    const std::vector<T>* values(std::string_view name) const {
        const Layer* layer = find(name);
        return layer == nullptr ? nullptr : std::get_if<std::vector<T>>(&layer->values);
    }

    template <typename T>
    std::vector<T>* values(std::string_view name) {
        Layer* layer = find(name);
        return layer == nullptr ? nullptr : std::get_if<std::vector<T>>(&layer->values);
    }

    /**
     * Add an attribute, with the type's zero for each of count parts. An attribute already of
     * the name, domain and type is kept as it is.
     *
     * @return the attribute, or why there is none: the name is empty, another attribute of the
     *         name has another domain or type, or a Weights is not named WEIGHTS and on points
     **/
    [[nodiscard]] std::expected<Layer*, v3d::type::Failure> add(std::string_view name, Domain domain, Type type, std::size_t count);

    /**
     * @return whether there was an attribute of the name to remove
     **/
    bool remove(std::string_view name);

    /**
     * Give every attribute on a domain one more value, the type's zero.
     **/
    void grow(Domain domain);

    /**
     * Keep some values of every attribute on a domain, in a new order: the value at entry i is
     * the one that was at kept[i].
     **/
    void select(Domain domain, const std::vector<Index>& kept);

    /**
     * Give every attribute on a domain count values of the type's zero, in place of those it
     * held.
     **/
    void reset(Domain domain, std::size_t count);

    /**
     * Copy every attribute's value on a domain from one part to another.
     **/
    void copyPart(Domain domain, Index from, Index to);

    /**
     * One part's share of a blended value.
     **/
    struct Weight {
        Index part = 0;
        float weight = 0.0F;
    };

    /**
     * A part's new value, made from the values of other parts on the same domain.
     **/
    struct Blend {
        Index into = 0;
        std::vector<Weight> from;
    };

    /**
     * Give parts on a domain values blended from other parts, in every attribute on the domain.
     *
     * A Float, a vector, a Uv or a Color is the sum of each part's value times its weight. A
     * Bool or an Int cannot be blended, so it takes the value of the part with the most weight,
     * the first of those that tie. A Weights is in every group any part is in, as
     * weight::mixed() has it. A blend from no part gives the type's zero. Every value is made
     * from the values as they were before the call, so a part can be blended into and from at
     * once.
     **/
    void blend(Domain domain, const std::vector<Blend>& blends);

    /**
     * Whether every attribute holds one value for each part of its domain, and its values are
     * the alternative its type holds. A Weights must be named WEIGHTS and on points, with each
     * list in group order, no group twice, and each weight above 0 and at most 1.
     *
     * @param counts how many parts each domain has, by Domain
     * @return nothing, or which attribute is wrong
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> validate(const Counts& counts) const;

    /**
     * @return values of a type's zero, count of them
     **/
    static Values zeros(Type type, std::size_t count);

 private:
    /**
     * The alternatives of Values, in order.
     **/
    static constexpr std::size_t BOOLS = 0;
    static constexpr std::size_t INTS = 1;
    static constexpr std::size_t FLOATS = 2;
    static constexpr std::size_t PAIRS = 3;
    static constexpr std::size_t TRIPLES = 4;
    static constexpr std::size_t QUADS = 5;
    static constexpr std::size_t LISTS = 6;

    /**
     * @return which alternative of Values a type's values are held in
     **/
    static std::size_t alternative(Type type);

    /**
     * Whether a Weights is where one may be, and each of its lists is sound.
     **/
    static std::expected<void, v3d::type::Failure> weightsSound(const Layer& layer);

    /**
     * @return a domain's parts named in the plural, for a failure's reason
     **/
    static const char* domainName(Domain domain);

    std::vector<Layer> layers_;
};

};  // namespace v3d::brep
