/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <expected>
#include <string>

#include "Command.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * A change to the deformers of one mesh item: one added, taken out, renamed, switched on or off,
 * moved in the order they run, or bound to the surface of another mesh.
 *
 * It holds the item's whole stack from before the change and from after it, and undo and redo give
 * the item either. A deformer taken out takes the curves of its numbers with it, and undo puts them
 * back.
 *
 * Each function that makes a change leaves the scene as it is, and redo() makes the change. A
 * deformer is named by its name, which no other in its stack has.
 **/
class Deform final : public Command {
 public:
    /**
     * A change to make, or why there is none. A change that changes nothing is empty().
     **/
    using Made = std::expected<boost::shared_ptr<Deform>, v3d::type::Failure>;

    /**
     * Which deformer of which item a change is to.
     **/
    struct Subject final {
        boost::shared_ptr<scene::Scene> scene;
        boost::shared_ptr<scene::item::Mesh> mesh;
        std::string deformer{};
    };

    /**
     * Add a deformer of a kind to run after the others, on, with its kind's initial numbers. A
     * blend shape runs after the item's other blend shapes that come first, and before every other
     * deformer. It is given the document's next id when this is called.
     *
     * @param kind the name of one of the scene's kinds
     * @param name what it is called, or empty for its kind's name with a capital. A name another
     *        has takes the lowest free number after a dot
     **/
    [[nodiscard]] static Made add(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::Mesh>& mesh,
        const std::string& kind, const std::string& name);

    [[nodiscard]] static Made remove(const Subject& subject);

    /**
     * Give a deformer a name, made unique as add() makes one.
     **/
    [[nodiscard]] static Made rename(const Subject& subject, const std::string& name);

    /**
     * Switch a deformer on or off. One that is off keeps its place, its numbers and its curves.
     **/
    [[nodiscard]] static Made enable(const Subject& subject, bool on);

    /**
     * Move a deformer to a place in the order, 0 for the first to run.
     *
     * @return the change, or why there is none: the stack has no such place
     **/
    [[nodiscard]] static Made reorder(const Subject& subject, std::size_t place);

    /**
     * Bind a mesh to the surface of another, both as they show, so that it follows that surface.
     * The points bound are those the wrap is given by the deformers before it, so the mesh then
     * shows as those deformers leave it.
     *
     * @param subject the deformer is the wrap to bind, or empty for the one bound to the surface
     *        already, and for a new one after the others when there is none
     * @param surface the mesh to follow, or null for the one the wrap follows already
     * @return the change, or why there is none: a mesh of the two has no surface or no points or is
     *         scaled to nothing, or the surface follows the mesh in turn
     **/
    [[nodiscard]] static Made bind(const Subject& subject, const boost::shared_ptr<scene::item::Mesh>& surface);

    void undo() override;
    void redo() override;
    std::string name() const override;

    /**
     * @return whether the change changes nothing
     **/
    bool empty() const;

    /**
     * @return what the change did, in words, or that it changes nothing
     **/
    const std::string& said() const noexcept;

 private:
    Deform(const Subject& subject, const std::string& name);

    /**
     * The start of a change to the deformer a subject names.
     *
     * @param name what the change is called, which begins a refusal
     **/
    static Made begun(const Subject& subject, const std::string& name);

    /**
     * @return the deformer the change is to, as it was before
     **/
    const scene::deform::Deformer& deformer() const;

    Subject subject_;
    std::string name_;
    std::string said_;
    scene::deform::Stack before_;
    scene::deform::Stack after_;
    scene::Curves curves_;
};

};  // namespace v3d::editor::command
