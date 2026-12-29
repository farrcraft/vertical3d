/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/control/figure/Edits.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/control/Panel.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/view/figure/Figures.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "Row.h"
#include "Source.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

/**
 * The view of a figure's draw order.
 **/
namespace v3d::editor::control::figure::order {

/**
 * The draw order view: an editor that lists the slots of one figure in their draw order, the front
 * at the top.
 *
 * It lists the figure that is selected or has a selected joint. With several, and with none, it
 * stays with the one it listed last, and starts with the first in the scene.
 *
 * A row shows its slot's name, its blend mode, and an eye that hides and shows it as the
 * outliner's does. A slot the views do not show is dimmed. A slot says where a clipping polygon
 * starts and ends, and the slots it clips are indented.
 *
 * A click chooses the slot, as a click on its row in the outliner does. A row that is dragged takes
 * its slot along, or every chosen slot of the figure when it is one of them. Those come together
 * around the row that is held. The scene follows each step of the drag, which is one change when
 * the row is let go. A row held where it was pressed leaves every slot where it was.
 **/
class OrderPanel final : public Panel {
 public:
    /**
     * The kind of a draw order editor.
     **/
    static constexpr std::string_view KIND = "draw-order";

    /**
     * What the panel reads and changes.
     **/
    struct Parts final {
        boost::shared_ptr<document::Document> document;
        boost::shared_ptr<const Source> order;                      /**< the order that is listed **/
        boost::shared_ptr<selection::ChosenSlots> slots;            /**< the slots chosen in the scene's figures **/
        boost::shared_ptr<Edits> edits;                             /**< hides and shows a slot **/
        boost::shared_ptr<view::figure::Figures> figures;           /**< the figures as the views show them, or null to tell of no clip **/
        std::function<v3d::ui::Image(const std::string&)> icons;    /**< the image of an icon's source, or empty for no icons **/
        std::function<bool()> adding;                               /**< whether a click adds to the selection, or empty for never **/
        LiveChange::Report report;                                  /**< told what each drag did **/
    };

    explicit OrderPanel(const Parts& parts);

    void draw(const Drawn& drawn) override;

    /**
     * Record a drag under way in an editor, and drop what is held of it.
     **/
    void forget(std::size_t editor) override;

 private:
    /**
     * A drag of a row.
     **/
    struct Drag final {
        std::int64_t slot = 0;              /**< the id of the slot whose row is held **/
        std::set<std::int64_t> moving{};    /**< the ids of the slots that move **/
        Source::Order start{};              /**< the order before the drag **/
        std::size_t from = 0;               /**< the row held before the drag, from 0 at the front **/
        std::size_t to = 0;                 /**< the row it was last taken to **/
    };

    /**
     * What one editor keeps between frames.
     **/
    struct State final {
        std::int64_t figure = 0;    /**< the document id of the figure it listed last, or 0 for none **/
        std::optional<Drag> drag;
    };

    /**
     * What the rows did with the cursor this frame.
     **/
    struct Held final {
        std::optional<std::size_t> row{};   /**< the row that is dragged **/
        float cursor = 0.0F;                /**< how far the cursor is down the window **/
        bool released = false;              /**< whether it is let go **/
        float top = 0.0F;                   /**< the top of the first row **/
        float pitch = 0.0F;                 /**< from the top of a row to that of the next **/
    };

    /**
     * @return the figure an editor lists, or an empty pointer for a scene with none
     **/
    boost::shared_ptr<scene::item::flat::Figure> listed(State* state) const;

    /**
     * Draw a row, and do what a click on it asks for.
     **/
    void drawRow(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::flat::Figure>& figure, const std::vector<Row>& rows, std::size_t index,
        const State& state, Held* held);

    /**
     * Draw what a row says over the place it was drawn in: its name, its blend mode and its clips.
     * @param corner the top right corner of the row
     **/
    void write(v3d::ui::Immediate* ui, const Row& row, const glm::vec2& corner, bool selected) const;

    /**
     * Start, follow or end the drag of a row.
     **/
    void follow(const boost::shared_ptr<scene::item::flat::Figure>& figure, const std::vector<Row>& rows, const Held& held, State* state);

    /**
     * @return the order that a drag makes
     **/
    static Source::Order reached(const Drag& drag);

    v3d::ui::Image image(const std::string& source) const;

    Parts parts_;
    LiveChange live_;
    std::map<std::size_t, State> states_;
};

};  // namespace v3d::editor::control::figure::order
