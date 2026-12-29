/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/figure/Look.h>
#include <vertical3d/src/scene/figure/Paint.h>
#include <vertical3d/src/scene/figure/Surface.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Form.h"
#include "Frames.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::exchange::drawn {

/**
 * The figures of a scene as meshes, for a format that holds no cut-out rig.
 *
 * Each part a figure shows is a node beneath the figure's, named after its slot, with a mesh in the
 * figure's space. It moves as Form says, with the cut that Clips finds. The nodes of the figure's
 * joints are written beside them. A part's material and its marks for moya are those a render of
 * the scene has.
 *
 * Every part lies in the figure's plane, where moya goes by the order it is marked with. For any
 * other program, each stands in front of the one before it by a gap that a distance in the scene
 * can still tell.
 **/
class Drawn final {
 public:
    /**
     * @param locate gives the whole path of an image file, from the path the scene names it by
     * @param notes gains one for each figure that is written, with what the meshes do not say of
     *        it, and one for each that cannot be
     **/
    Drawn(const Scene& scene, const Locate& locate, std::vector<std::string>* notes);

    /**
     * @return whether an item is a joint of one of the figures, with nothing but more of its joints
     *         beneath it
     **/
    bool joint(const item::Item& item) const;

    /**
     * Add the parts of each figure.
     *
     * @param nodes the node of each item, by its document id
     * @param made the scene that has those nodes
     **/
    void add(const std::unordered_map<std::int64_t, std::size_t>& nodes, v3d::interchange::Scene* made);

 private:
    using Nodes = std::unordered_map<std::int64_t, std::size_t>;

    /** What the note of a figure says of its slots, each list by their names. **/
    struct Told final {
        std::size_t parts = 0;
        float gap = 0.0F;                   /**< between two parts, in the world **/
        std::vector<std::string> blended{};
        std::vector<std::string> held{};    /**< those whose cut changes, with the frame it is from **/
        std::vector<std::string> blank{};   /**< those whose image cannot be read **/
    };

    /** The distance between two parts in the world, and in the figure's own space. **/
    float gap() const;
    float gapIn(const Frames::Shown& shown) const;

    /** Add one part of a figure, unless a clip leaves nothing of it. **/
    void addPart(const Frames::Shown& shown, const figure::Surface& surface, const Nodes& nodes, v3d::interchange::Scene* made, Told* told);

    /** Give a node and its mesh the points of a part, and what moves them. **/
    void animate(const Frames::Shown& shown, const Form& form, float depth, const Nodes& nodes, v3d::interchange::Node* node, v3d::interchange::Scene* made) const;

    /**
     * Whether a part is seen and drawn, by the flags of the joints from its slot's up to the
     * figure.
     **/
    void show(const Frames::Shown& shown, std::size_t slot, v3d::interchange::Node* node) const;

    /** The index of a look's material, made the first time a part has it. **/
    std::size_t material(const boost::shared_ptr<const figure::Look>& look, v3d::interchange::Scene* made);

    /** An image a rig names as a render reads it, or nothing for one that cannot be read. **/
    const std::optional<figure::Paint::Picture>& picture(const std::string& texture);

    void note(const Frames::Shown& shown, const Told& told);

    const Scene& scene_;
    Locate locate_;
    std::vector<std::string>* notes_;
    Frames frames_;
    std::unordered_set<std::int64_t> joints_;
    std::map<boost::shared_ptr<const figure::Look>, std::size_t> materials_;
    std::map<std::string, std::optional<figure::Paint::Picture>> pictures_;     /**< by the texture's name **/
};

};  // namespace v3d::editor::scene::exchange::drawn
