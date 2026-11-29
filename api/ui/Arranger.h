/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/geometry/Bound2D.h>
#include <api/ui/paint/Text.h>
#include <api/ui/paint/Emphasis.h>
#include <api/ui/paint/Type.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::render::realtime::canvas {
class Canvas;
};  // namespace v3d::render::realtime::canvas

namespace v3d::ui {

class Component;
class Container;

namespace style {
class Resolver;
};  // namespace style

namespace component {
class Box;
class Button;
class CheckBox;
class Label;
class SelectList;
class TabBar;
class Toolbar;
};  // namespace component

namespace component::menu {
class Bar;
class Item;
class Menu;
};  // namespace component::menu

/**
 * Works out where every component of a tree goes, and leaves each holding the box it was
 * put in.
 *
 * **One pass decides both what is drawn and what is clicked**, so a hit box cannot drift
 * from the thing it belongs to. The layout pass is here and the drawing is
 * ComponentRenderer's, joined by a callback, so a box can be resolved without a canvas and
 * the drawing side holds no layout arithmetic.
 *
 * Nothing here is retained. A component's position() and size() are the output, written as
 * the pass reaches it, so nothing has a box until the pass has reached it.
 **/
class Arranger final {
 public:
    /**
     * Draw one component, whose box has just been written onto it.
     *
     * Called between resolving a box and filling it. It is a callback, so the layout pass
     * names no renderer, and a test can watch it place a tree without drawing one.
     **/
    typedef std::function<void(v3d::render::realtime::canvas::Canvas*, const boost::shared_ptr<Component>&)> Paint;

    /**
     * How thick the rule along a strip's far edge is, and the gap it puts between one
     * strip and the next.
     **/
    static const float ruleWidth;

    /**
     * @param body what the ui's text is measured and wrapped through, which sizes a
     *      label, a button and a tab
     * @param styles where a component's colours and metrics come from. Held by reference,
     *      because the renderer owns it, and a theme change must reach the arranger
     **/
    Arranger(const paint::Type& body, const style::Resolver& styles);

    /**
     * Lay a component out inside a box that has already been resolved, and draw it and
     * everything it holds.
     *
     * The canvas and the paint are both optional. Given neither, this resolves every box
     * and draws nothing.
     *
     * @param canvas what is drawn into and clipped against, or null to place and not draw
     * @param component the component laid out, which does nothing when null or hidden
     * @param bounds where this component goes, which its parent worked out
     * @param paint what fills each box as it is written, or empty to place and not draw
     **/
    void walk(v3d::render::realtime::canvas::Canvas* canvas, const boost::shared_ptr<Component>& component,
        const v3d::type::geometry::Bound2D& bounds, const Paint& paint) const;

    /**
     * A component's natural size, which an Auto extent resolves to: the width of a label's
     * text, the side of an icon, the room a button's label needs.
     *
     * A component with no natural size takes the room it was offered. Nothing here reads a
     * box an earlier pass wrote.
     *
     * The component is not const because a select list caches the width of its widest row
     * on itself.
     *
     * @param component the component measured
     * @param room the room the component is offered. A flow box offers no room along the
     *      line it lays out, because its children share the line. An Auto extent along
     *      that line is then the component's natural size and nothing more
     **/
    glm::vec2 natural(Component& component, const v3d::type::geometry::Bound2D& room) const;

    /**
     * Where each strip of a container goes, and how much of the canvas they take between
     * them.
     *
     * Every menu bar takes a band at the top. Each top toolbar takes a band under those, in
     * the order the container lists them. Each left toolbar runs down the side, below all
     * of the bands.
     *
     * Both the draw and ComponentRenderer::insets() use this, so the area an app is told it
     * has always matches where the strips are drawn.
     *
     * @param container the container whose visible strips are stacked
     * @param strips filled with one toolbar and its top left corner per strip, in the
     *      order they are drawn; null when only the total is wanted
     * @param bars filled with the container's menu bars; null when only the total is
     *      wanted. The bars are drawn last. An open menu drops a panel over the strips
     *      below it.
     * @return the left inset in x and the top inset in y, in pixels
     **/
    glm::vec2 stack(const Container& container,
        std::vector<std::pair<boost::shared_ptr<component::Toolbar>, glm::vec2>>* strips,
        std::vector<boost::shared_ptr<component::menu::Bar>>* bars) const;

    /**
     * Where a tab bar's chosen page goes - the room the strip and its rule leave under
     * them.
     **/
    v3d::type::geometry::Bound2D page(const component::TabBar& bar) const;

    /**
     * How much room one button asks for along a strip - its icon's side when it names one,
     * and otherwise its label's width.
     **/
    float extent(const component::Button& button) const;

    /**
     * How wide a toolbar's widest button is, which sizes a column. A row does not use it.
     **/
    float widest(const component::Toolbar& bar) const;

    /**
     * Leave a component holding the bounds it was put in, which the cursor is tested
     * against. Every box is written through this, in a layout pass and in a draw.
     **/
    static void place(Component& component, const v3d::type::geometry::Bound2D::Area& area);

    /**
     * The size a component is drawn at: the box layout gave it, or its natural size when it
     * was drawn without one.
     **/
    glm::vec2 drawn(Component& component) const;

    /**
     * Place a toolbar and every button on it. A row spans the room from its corner and is a
     * strip high; a column is as wide as its widest button and runs the height of the room.
     *
     * @param bar the toolbar placed
     * @param corner the strip's top left corner, in pixels
     * @param room the extent of what the strip is drawn into, the canvas
     **/
    void strip(component::Toolbar& bar, const glm::vec2& corner, const glm::vec2& room) const;

    /**
     * Place each tab of a tab bar along the top of the bar's box, and leave the bar holding
     * the boxes, which the cursor is tested against. Each tab is as wide as its label set in
     * the title weight, as the chosen tab is drawn, so choosing a tab moves none of them.
     * walk() calls this as it places a tab bar.
     **/
    void tabs(component::TabBar& bar) const;

    /**
     * How a menu bar title's room is shared out: its icon or its label, its drop mark, and a
     * named icon's label after the mark, with the padding about them. Each offset is from the
     * title's left edge.
     **/
    struct Title final {
        float content = 0.0F;    /**< the icon's side, or the label's width **/
        float contentAt = 0.0F;  /**< where the icon or the label starts **/
        float mark = 0.0F;       /**< the drop mark's width, or none **/
        float markAt = 0.0F;     /**< where the middle of the drop mark is **/
        float name = 0.0F;       /**< the width of the label a named icon's title shows after it, or none **/
        float nameAt = 0.0F;     /**< where that label starts **/
        float extent = 0.0F;     /**< the whole title, padding and all **/
    };

    /**
     * @return the room a menu bar title takes on a bar the height given. An icon is as large as
     *         the dressing's icon size or the bar, whichever is smaller. A named icon's label
     *         is measured in the title weight it is written in
     **/
    Title title(const component::menu::Menu& menu, const std::string& label, float height) const;

    /**
     * Place a menu bar and each of its titles. A docked bar runs along the top of the room, a
     * strip high, and any other goes where its layout puts it. The titles run along it from a
     * half padding in, each as wide as title() says.
     *
     * @param bar the menu bar placed
     * @param room the extent of what the bar is drawn into, the canvas
     * @return where a note after the titles starts
     **/
    float bar(component::menu::Bar& bar, const glm::vec2& room) const;

    /**
     * Where one of a menu bar's open panels hangs from. The panel the bar dropped hangs under
     * the open title. Each flyout comes out of the right hand edge of the panel before it,
     * level with the item it came from. panel() then moves it back into the room.
     *
     * @param bar the menu bar, placed by bar()
     * @param depth which open panel, outermost first, below the count of bar.panels()
     **/
    static glm::vec2 drop(const component::menu::Bar& bar, std::size_t depth);

    /**
     * Place a menu bar's open panel and its items, hanging from an origin and moved back into
     * the room where it would hang off an edge.
     *
     * @param menu the menu whose panel is placed. One with no items is left where it is
     * @param origin where the panel's top left corner goes when it fits, in pixels
     * @param room the extent of what the panel is drawn into, the canvas
     * @param shortcuts how wide the panel's widest shortcut is, which a column right of the
     *        labels makes room for. Zero leaves no column
     **/
    void panel(component::menu::Menu& menu, const glm::vec2& origin, const glm::vec2& room, float shortcuts = 0.0F) const;

    /**
     * Place a game menu's level and its items, centred in the room's safe area. A level too
     * large for the safe area keeps its top left corner inside it.
     *
     * The level's title goes above its items, and the level is as wide as the wider of its
     * title and its widest row. A row is its label and a column for the values. A label is as
     * wide as the wider of the body text and the chosen item's setting, so the level does not
     * change width as the choice moves.
     *
     * @param level the level placed. One with no items is left where it is
     * @param room the extent of what the level is drawn into, the canvas
     * @param values how wide the level's widest value is, which a column right of the labels
     *        makes room for. Zero leaves no column
     **/
    void centred(component::menu::Menu& level, const glm::vec2& room, float values = 0.0F) const;

    /**
     * Set a centred menu's title and its chosen item apart from the body text.
     **/
    void emphasis(const paint::Emphasis& sets);

    /**
     * @return how tall a centred menu's title is, with the gap under it, or zero for a level
     *         with no title
     **/
    float heading(const component::menu::Menu& level) const;

    /**
     * The part of a window everything a game shows stays inside, clear of the edges a
     * television can cut off. It is a share of the width in from each side, and a share of the
     * height in from the top and the bottom.
     **/
    static v3d::type::geometry::Bound2D safe(const glm::vec2& room) noexcept;
    static constexpr float safeSides = 0.05F;
    static constexpr float safeEnds = 0.04F;

    /**
     * How wide a flyout panel's mark column is, as a fraction of a line - the room on each
     * side of its labels for a check mark and a submenu arrow.
     **/
    static constexpr float markColumn = 0.9F;

    /**
     * How tall a separator's row is, as a fraction of a line.
     **/
    static constexpr float separatorShare = 0.5F;

    /**
     * @return how tall an item's row is: a line, or a separator's share of one
     **/
    float row(const component::menu::Item* item) const;

 private:
    /**
     * A label's natural size: the width of its text, and a line, or the rows it wraps into
     * when it is given a width.
     **/
    glm::vec2 labelSize(const component::Label& label, const v3d::type::geometry::Bound2D& room) const;

    /**
     * A check box's or a radio button's natural size: the mark, the gap after it and the
     * label, on a row as tall as the taller of the mark and a line of text.
     **/
    glm::vec2 markSize(const component::CheckBox& box) const;

    /**
     * A select list's natural size. Its width is its widest row. Its height is the room it is
     * offered, and that decides how many rows it shows.
     *
     * The list is not const because it caches the width of its widest row.
     **/
    glm::vec2 listSize(component::SelectList* list, const v3d::type::geometry::Bound2D& room) const;

    /**
     * @return the serial the next arranger takes. It starts at one because a list that has never
     *      been measured holds zero
     **/
    static std::uint64_t nextSerial() noexcept;

    /**
     * The room a flow box offers each child: none along the line it lays out, the whole of
     * it across.
     **/
    static v3d::type::geometry::Bound2D lineRoom(bool vertical, const v3d::type::geometry::Bound2D& bounds);

    /**
     * The size a child of a flow box asks for in the room it is offered, resolved against the
     * box's extent.
     **/
    glm::vec2 childSize(Component& child, const v3d::type::geometry::Bound2D& room, const glm::vec2& extent) const;

    /**
     * Write the boxes of a flow box's children - along the line by what each asks for, and
     * across it by the box's width when it stretches them.
     *
     * @param bounds the box the children are laid out inside
     * @param boxes filled with one box per child, in the order the children are held
     **/
    void arrange(const component::Box& box, const v3d::type::geometry::Bound2D& bounds,
        std::vector<v3d::type::geometry::Bound2D>* boxes) const;

    /**
     * The natural size of a flow box: the room it is offered, or for one that wraps, the line
     * it is given and the depth of the lines its children come to.
     **/
    glm::vec2 box(const Component& component, const v3d::type::geometry::Bound2D& room) const;

    /**
     * The same for a box that wraps: along a line until the next child would pass its end,
     * then on a new line. A child longer than the line has a line of its own.
     *
     * @return how far across its lines the children reach, which is the box's natural size
     *         in that direction
     **/
    float wrapped(const component::Box& box, const v3d::type::geometry::Bound2D& bounds,
        std::vector<v3d::type::geometry::Bound2D>* boxes) const;

    /**
     * @return how wide a centred menu's label is, in the wider of the body text and the chosen
     *         item's setting
     **/
    float choice(const component::menu::Item* item) const;

    paint::Type type_;
    paint::Emphasis emphasis_;
    const style::Resolver& styles_;
    /**
     * Which arranger this is, unique for the life of the program. A list caches its widest
     * row against this serial. A new measure comes with a new arranger, so the list then
     * measures again.
     **/
    std::uint64_t serial_;
};

};  // namespace v3d::ui
