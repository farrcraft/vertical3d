/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/control/rig/SkinRows.h>
#include <vertical3d/src/control/shading/NameField.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/tool/WeightBrush.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>

#include "Parts.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::deform {

/**
 * The rows of a mesh item's deformers, in the order they run, and the lists that add another.
 *
 * A row has its kind's icon, its name, and an eye that switches it on and off. A click on the row
 * folds what is under it: its name, buttons that move it and take it out, what it refers to, and
 * its numbers with a count of the keys of each. A skin shows what it follows. Every change is one
 * of the document's operations.
 **/
class StackRows final {
 public:
    /**
     * What gives the image an icon's source resolves to.
     **/
    using Icons = std::function<v3d::ui::Image(const std::string& source)>;

    explicit StackRows(const Parts& parts);

    /**
     * Resolve the rows' icons and eyes through this. With none, no row has either.
     **/
    void icons(const Icons& resolve);

    /**
     * Leave the groups this brush has locked as they are when a skin's weights are made. Without it
     * none is locked.
     **/
    void brush(const boost::shared_ptr<const tool::WeightBrush>& brush);

    /**
     * Draw the deformers of a mesh item.
     *
     * @param editor the editor's id, which keeps its folds apart from another's
     * @param numbers draws the numbers of the deformers
     **/
    void draw(v3d::ui::Immediate* ui, std::size_t editor, const boost::shared_ptr<scene::item::Mesh>& mesh, const Numbers& numbers);

    /**
     * Drop which rows an editor has folded.
     **/
    void forget(std::size_t editor);

 private:
    using Subject = command::Deform::Subject;

    /**
     * What one editor keeps between frames.
     **/
    struct State final {
        std::set<std::int64_t> folded;                      /**< the ids of the deformers whose rows are folded **/
        std::set<std::int64_t> unlisted;                    /**< the ids of the skins whose lists of groups are folded **/
        std::map<std::int64_t, shading::NameField> names;   /**< the name field of each deformer drawn, by its id **/
    };

    /**
     * A deformer and where it is in its stack.
     **/
    struct Placed final {
        scene::deform::Deformer deformer;
        std::size_t place = 0;
        std::size_t count = 0;  /**< how many deformers the stack has **/
    };

    /**
     * Draw one deformer.
     **/
    void row(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Mesh>& mesh, const Placed& placed, const Numbers& numbers, State* state) const;

    /**
     * Draw the buttons that move a deformer in the order and take it out.
     **/
    void buttons(v3d::ui::Immediate* ui, const Subject& subject, const Placed& placed) const;

    /**
     * Draw what a deformer refers to, by its kind: the target of a blend shape, the lattice a mesh
     * bends by, or the mesh a wrap follows. A wrap that has to be bound again says why.
     **/
    void refersTo(v3d::ui::Immediate* ui, const Subject& subject, const scene::deform::Deformer& deformer) const;
    void surface(v3d::ui::Immediate* ui, const Subject& subject, const scene::deform::Deformer& deformer) const;

    /**
     * Draw the lists that add a deformer. A choice from one adds a blend shape of a target the
     * geometry has, or of the shape of another mesh, or a lattice, or a wrap. A mesh with no skin
     * can be bound to a skeleton.
     **/
    void add(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Mesh>& mesh) const;

    Parts parts_;
    rig::SkinRows skin_;
    Icons icons_;
    std::map<std::size_t, State> states_;
};

};  // namespace v3d::editor::control::deform
