/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/ui/graph/Graph.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/control/Panel.h>
#include <vertical3d/src/selection/ChosenMaterial.h>

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "InputWidgets.h"
#include "NameField.h"
#include "PatternGraph.h"
#include "PatternList.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::shading {

/**
 * The pattern graph: the chosen material's terminals and pattern nodes, the links between them, and
 * beside them a column with the selected node's name and inputs or the list a node is added from.
 *
 * Every edit is an operation on the document, so each is one change in the history. A drag of nodes
 * or of a link is one, made when it ends. The chosen material is shared with the materials panel
 * and the material editor.
 **/
class PatternEditor final : public Panel {
 public:
    /**
     * The kind of a pattern graph.
     **/
    static constexpr std::string_view KIND = "patterns";

    /**
     * @param adding whether a click adds a node to the selection, as while shift is held
     **/
    PatternEditor(const InputWidgets::Parts& parts, const boost::shared_ptr<selection::ChosenMaterial>& chosen,
        const std::function<bool()>& adding);

    /**
     * Draw one pattern graph into a region of the window, and make the edits asked for.
     *
     * @param editor the editor's id, which keeps its selection and its pan apart from another's
     **/
    void draw(v3d::ui::Immediate* ui, std::size_t editor, const glm::vec4& region);

    /**
     * Draw one pattern graph into the region its area gives it.
     **/
    void draw(const Drawn& drawn) override;

    /**
     * Drop what is held of an editor, and record an edit under way.
     **/
    void forget(std::size_t editor) override;

    /**
     * Delete the nodes selected in an editor, as one change.
     *
     * @return whether the editor is one of this panel's that was not being typed in, so the key
     *         that asked was the panel's
     **/
    bool remove(std::size_t editor);

    /**
     * Drop the drag under way in an editor, changing nothing.
     * @return whether there was one
     **/
    bool cancel(std::size_t editor);

 private:
    using Address = PatternGraph::Address;

    /**
     * What one editor keeps between frames.
     **/
    struct State final {
        v3d::material::Id material{};
        PatternGraph shown{};
        v3d::ui::graph::Graph graph{};
        PatternList list{};
        NameField name{};
        bool all = false;         /**< whether the surface has every input **/
        bool typing = false;      /**< whether a field of the panel's layer held the keyboard last frame **/
        glm::vec2 size{ 0.0F };   /**< how large the graph was drawn last frame, in its own pixels **/
    };

    /**
     * How wide the column is: a number of lines, and at most a part of the editor.
     **/
    static constexpr float COLUMN = 16.0F;
    static constexpr float MOST = 0.45F;

    boost::shared_ptr<const v3d::material::Material> material() const;

    void column(v3d::ui::Immediate* ui, const v3d::material::Material& material, State* state);
    void node(v3d::ui::Immediate* ui, const v3d::material::Material& material, State* state);
    void inputs(v3d::ui::Immediate* ui, const v3d::material::Material& material, const Address& address, const State& state);
    void graph(v3d::ui::Immediate* ui, const v3d::material::Material& material, State* state);

    /**
     * The nodes selected in an editor, but for the surface, which a material keeps.
     **/
    static std::vector<Address> deletable(const State& state);

    /**
     * Delete nodes of an editor's material as one change.
     **/
    void remove(const State& state, const std::vector<Address>& nodes);

    /**
     * Add a node of a definition in the middle of what the graph shows, and select it.
     **/
    void add(const std::string& definition, State* state);

    InputWidgets::Parts parts_;
    boost::shared_ptr<selection::ChosenMaterial> chosen_;
    std::function<bool()> adding_;
    InputWidgets widgets_;
    std::map<std::size_t, State> states_;
};

};  // namespace v3d::editor::control::shading
