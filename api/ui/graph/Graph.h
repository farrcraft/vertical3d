/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

/**
 * A graph of nodes joined by links, drawn and edited in the immediate layer.
 **/
namespace v3d::ui::graph {

/**
 * A widget that shows nodes with named inputs and outputs, and the links between them.
 *
 * The caller holds the nodes and links, and passes them to draw() each frame. The widget changes
 * none of them: draw() returns the edits a person made, and the caller applies those it accepts.
 * A whole drag is one edit, returned on the frame it ends, so the caller records it as one change.
 *
 * The widget holds what is only its own between frames: the selection, how far the graph is
 * panned, and the drag under way. A caller that shows two graphs has one Graph for each.
 *
 * Positions are in pixels at a scale of 1, so a graph laid out on one monitor keeps its shape on
 * another.
 **/
class Graph final {
 public:
    /**
     * What tells a node from the others of its graph.
     **/
    typedef std::uint64_t NodeId;

    /**
     * One named input or output of a node.
     **/
    struct Socket final {
        std::string name;                 /**< drawn beside it, and what a link names it by. Unique among its node's inputs, or its outputs **/
        std::optional<glm::vec4> colour;  /**< what it and its links are drawn in, such as its type's colour, in place of secondary text **/
    };

    /**
     * A node, whose sockets are drawn down its sides: the inputs at the left and the outputs at
     * the right.
     **/
    struct Node final {
        NodeId id = 0;
        std::string title;
        glm::vec2 position{0.0F};  /**< its top left corner **/
        std::vector<Socket> inputs{};
        std::vector<Socket> outputs{};
    };

    /**
     * One end of a link: a socket of a node.
     **/
    struct End final {
        NodeId node = 0;
        std::string socket;

        bool operator==(const End& other) const = default;
    };

    /**
     * A link from an output to an input. An output has any number of links, and an input has one.
     **/
    struct Link final {
        End from;  /**< the output **/
        End to;    /**< the input **/

        bool operator==(const Link& other) const = default;
    };

    /**
     * What is shown. Nodes are drawn in order, so a later one is over an earlier one.
     **/
    struct Model final {
        std::vector<Node> nodes{};
        std::vector<Link> links{};
    };

    /**
     * How the widget is drawn and what it allows this frame.
     **/
    struct Look final {
        float height = 0.0F;  /**< how tall the widget is, in the canvas's pixels **/
        bool extend = false;  /**< whether a click adds a node to the selection or takes it out, as while shift is held **/
        /**
         * Whether a link may be made, for a caller whose sockets have types or whose graph has no
         * cycles. Without it, any output can be linked to any input of another node.
         **/
        std::function<bool(const Link& link)> accepts{};
    };

    /**
     * A node that was dragged, and where to.
     **/
    struct Move final {
        NodeId node = 0;
        glm::vec2 position{0.0F};
    };

    /**
     * What a person did this frame. The links in unlinked are removed before the one in linked is
     * added: one drag can take a link off one input and put it on another in place of a third.
     **/
    struct Edits final {
        bool selected = false;         /**< the selection changed **/
        std::vector<Move> moved{};     /**< every node of a drag that ended **/
        std::vector<Link> unlinked{};  /**< links to remove **/
        std::optional<Link> linked{};  /**< a link to add **/
    };

    /**
     * Draw the graph across the row, and act on the cursor.
     *
     * - A click on a node selects it alone, and on nothing selects none. A press on a node that is
     *   not selected selects it before it drags.
     * - Dragging a node moves the selection. Dragging where there is no node pans, and the wheel
     *   pans up and down.
     * - Dragging from an output to an input, or back, makes a link, in place of any the input had.
     * - Dragging from an input that has a link takes hold of the link's end. Let go over another
     *   input it moves there, and over no socket it is removed.
     *
     * @param ui the layer, inside begin() and end()
     * @param id the widget's id within the scope
     * @param model the nodes and links as they are
     * @param look its height, and what is allowed
     * @return the edits to make to the model
     **/
    Edits draw(Immediate* ui, const std::string& id, const Model& model, const Look& look);

    /**
     * The nodes selected. The widget takes no keys, so an app's own commands act on these, such as
     * one that deletes them. A node that leaves the model leaves the selection when next drawn.
     **/
    const std::set<NodeId>& selection() const noexcept;
    void select(const std::set<NodeId>& nodes);

    /**
     * Where the point at the widget's top left corner is in the graph.
     **/
    const glm::vec2& pan() const noexcept;
    void pan(const glm::vec2& corner) noexcept;

    /**
     * Pan so that the nodes are in the middle, when the graph is next drawn.
     **/
    void centre() noexcept;

    /**
     * Drop the drag under way, changing nothing, as an escape does.
     * @return whether there was one
     **/
    bool cancel() noexcept;

 private:
    enum class Drag : std::uint8_t {
        None,
        Pan,
        Move,
        Link
    };

    /**
     * Which side of a node a socket is on.
     **/
    enum class Side : std::uint8_t {
        Input,
        Output
    };

    /**
     * A socket found in the model, or under the cursor.
     **/
    struct Found final {
        End end;
        Side side = Side::Input;
    };

    /**
     * What the cursor is on: a socket, a node, or nothing.
     **/
    struct Hit final {
        std::optional<NodeId> node;
        std::optional<Found> socket;
    };

    /**
     * Where the nodes were drawn this frame, in the canvas's pixels.
     **/
    struct Frame final {
        Immediate* ui = nullptr;
        const Model* model = nullptr;
        const Look* look = nullptr;
        glm::vec2 min{0.0F};
        glm::vec2 max{0.0F};
        std::vector<glm::vec2> sizes{};
    };

    static constexpr float DRAG_THRESHOLD = 3.0F;  // how far a press travels before it drags, in pixels
    static constexpr float WHEEL_ROWS = 3.0F;      // how many lines a notch of the wheel pans
    // sizes as fractions of a line
    static constexpr float SOCKET_RADIUS = 0.25F;
    static constexpr float GRAB_RADIUS = 0.6F;
    static constexpr float LEAST_WIDTH = 6.0F;
    static constexpr float LINK_WIDTH = 0.11F;
    static constexpr float LEAST_BEND = 1.5F;  // how far a link runs straight out of its socket
    static constexpr float GRID = 2.0F;
    static constexpr unsigned int LINK_PARTS = 24;
    // the room beside the names on a row, in paddings
    static constexpr float NAME_ROOM = 4.0F;
    static constexpr float DIMMED = 0.25F;  // the alpha of a socket the link being dragged cannot join

    /**
     * @return how large a node is drawn, wide enough for its title and its sockets' names
     **/
    static glm::vec2 measure(Immediate* ui, const Node& node);

    /**
     * @return a node's top left corner on the canvas, moved with the drag when it is being dragged
     **/
    glm::vec2 corner(const Frame& frame, const Node& node) const;

    /**
     * @return where a node's socket is on the canvas
     **/
    glm::vec2 socketAt(const Frame& frame, std::size_t node, Side side, std::size_t socket) const;

    /**
     * @return where a link's end is on the canvas, and its colour, or nothing when the model has no
     *         such socket
     **/
    std::optional<std::pair<glm::vec2, glm::vec4>> locate(const Frame& frame, const Found& found) const;

    Hit hit(const Frame& frame, const glm::vec2& cursor) const;

    void press(const Frame& frame, const glm::vec2& cursor, Edits* edits);
    void follow(const Frame& frame, const Immediate::Surface& surface);
    /**
     * Report what the drag did. The drag still shows this frame, since the caller applies the edits
     * after it is drawn.
     **/
    void release(const Frame& frame, const glm::vec2& cursor, Edits* edits);

    /**
     * Let go of the link being dragged.
     **/
    void drop(const Frame& frame, const glm::vec2& cursor, Edits* edits) const;

    /**
     * @return the link from the fixed end of the one being dragged to a socket, or nothing when the
     *         two cannot be joined
     **/
    std::optional<Link> joined(const Frame& frame, const Found& socket) const;

    void drawGrid(const Frame& frame) const;
    void drawLinks(const Frame& frame, const glm::vec2& cursor) const;
    void drawNode(const Frame& frame, std::size_t index) const;
    static void drawLink(const Frame& frame, const glm::vec2& from, const glm::vec2& to, const glm::vec4& colour);

    /**
     * Forget what the model no longer has.
     * @return whether the selection changed
     **/
    bool prune(const Model& model);

    std::set<NodeId> selection_;
    glm::vec2 pan_{0.0F};
    bool centre_ = false;

    Drag drag_ = Drag::None;
    bool travelled_ = false;     // whether the press has gone far enough to be a drag
    NodeId pressed_ = 0;         // the node a move started on
    glm::vec2 offset_{0.0F};     // how far the drag has moved the nodes, in the graph's units
    glm::vec2 grabbed_{0.0F};    // where the graph was panned to when a pan started
    Found fixed_;                // the end of the link being dragged that stays where it is
    std::optional<Link> taken_;  // the link that was taken hold of, when it was in the model
};

};  // namespace v3d::ui::graph
