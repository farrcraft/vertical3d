/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/geometry/Bound2D.h>
#include <api/ui/Clock.h>
#include <api/ui/Image.h>
#include <api/ui/input/Clipboard.h>
#include <api/ui/paint/Dressing.h>
#include <api/ui/paint/Plate.h>
#include <api/ui/paint/Text.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <entt/signal/sigh.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::render::realtime::canvas {
class Canvas;
};  // namespace v3d::render::realtime::canvas

namespace v3d::ui {

namespace paint {
class TextRenderer;
};  // namespace paint

namespace style {
class Theme;
};  // namespace style

namespace immediate {
class Context;
};  // namespace immediate

/**
 * A ui written as calls rather than as a tree.
 *
 * A panel is a sequence between begin() and end(). Each widget is placed where the layout
 * pen has got to and drawn onto the same quad canvas the retained components draw onto. It
 * is hit tested against the box it was just drawn in, and returns its result on the spot.
 * A widget is drawn from the state it shows each frame, so nothing has to be kept in step
 * with that state. That suits tool panels that read live state.
 *
 * Text is drawn through callbacks, as with ComponentRenderer. This class decides how wide a
 * string is and where it goes, and v3d::font turns it into glyphs.
 *
 * Which widget the cursor is on is decided as a frame is drawn and used by the next one,
 * so a widget drawn later takes the cursor from one under it. A widget that moved is
 * therefore hovered a frame late.
 *
 * A window clips what it holds to its own edges, through the canvas's clip rectangle, and
 * scrolls it. The content height is measured as it is drawn, so a window decides whether
 * it needs a scrollbar from what the frame before it held.
 *
 * Keys reach a text field as they arrive, through press() and typed(), between one frame
 * and the next. The field that holds the keyboard edits a line the layer keeps, and writes
 * it to the caller's string when it is next drawn.
 **/
class Immediate {
 public:
    /**
     * A widget's identity: its label hashed with whatever pushId() has put on the stack. Two
     * widgets with the same label in the same scope are one widget to the cursor.
     **/
    typedef std::uint64_t Id;

    /**
     * What the cursor did since the last frame. An app fills this from its input devices.
     * pressed and released are the edges of down, and each is true for one frame.
     **/
    struct Input final {
        Input() noexcept;

        glm::vec2 cursor;
        bool down;
        bool pressed;
        bool released;
        float wheel;  /**< notches turned since the last frame, away from the reader first **/
    };

    /**
     * @param text what text is laid out and drawn through
     * @param size the size text is drawn at, or 0 for the renderer's own
     **/
    explicit Immediate(const boost::shared_ptr<paint::TextRenderer>& text, float size = 0.0F);
    ~Immediate();

    // what the layer holds is its own, so it moves and is not copied
    Immediate(Immediate&&) noexcept;
    Immediate& operator=(Immediate&&) noexcept;
    Immediate(const Immediate&) = delete;
    Immediate& operator=(const Immediate&) = delete;

    /**
     * Replace what text is drawn through and its size, as when the text is rescaled. Everything
     * the layer remembers between frames - where windows were dragged, what is folded, how
     * far a list is scrolled - is kept. A window's title and a table's header are drawn in the
     * semibold face when the dressing's titleWeight asks for it.
     *
     * @param text what text is laid out and drawn through
     * @param size the size text is drawn at, or 0 for the renderer's own
     **/
    void text(const boost::shared_ptr<paint::TextRenderer>& text, float size = 0.0F);

    /**
     * Draw larger or smaller. Every size of the dressing goes back to the built-in one at this
     * scale, and a theme's sizes are multiplied by it, from the next theme(). The colours are
     * kept.
     **/
    void scale(float factor);

    /**
     * @return what every size is multiplied by, for a caller that draws at sizes of its own
     **/
    float scale() const noexcept;

    /**
     * The time the next frame is drawn at. A change of a widget's fill eases over the
     * dressing's hover duration on this clock. A layer that is never given a clock draws every
     * change at once.
     **/
    void clock(const Clock& now) noexcept;

    /**
     * @return the colours and metrics, to be changed in place. They start from
     *      paint::Dressing::tools()
     **/
    paint::Dressing& dressing() noexcept;

    /**
     * Read a theme's "tools" style into dressing(). The theme is not kept.
     *
     * A separate class from the "ui" class the retained components read, because a tool
     * panel uses the same keys at smaller sizes than a hud. A theme styles both, in two
     * classes.
     **/
    void theme(const boost::shared_ptr<style::Theme>& theme);

    /**
     * Start a frame. Everything drawn until end() goes onto this canvas.
     **/
    void begin(v3d::render::realtime::canvas::Canvas* canvas, const Input& input);

    /**
     * Finish a frame: settle who has the cursor for the next one, and age out what nothing
     * has drawn for retention frames.
     **/
    void end();

    /**
     * How many widgets the immediate ui holds state for.
     *
     * It keeps only a window's scroll and fold, a table's scroll and a tab strip's
     * selection, so this is a handful in a running app. A caller that builds ids out of
     * changing text can watch it to see the cost.
     **/
    std::size_t retained() const noexcept;

    /**
     * How many frames a widget that stops being drawn keeps what it was holding.
     *
     * Long enough that a panel behind a toggle comes back scrolled and folded as it was,
     * and short enough that a caller building ids out of changing text is bounded by what
     * it drew in the last second rather than by how long it has been running.
     **/
    static const std::uint64_t retention = 60;

    /**
     * Open a window at a place the caller decides. Dragging the title bar moves it from
     * there.
     *
     * The position is an anchor. A drag is kept in the window's retained state as a
     * displacement from it, so a window the caller repositions every frame follows and
     * keeps the offset it was dragged by. The displacement is clamped so the title bar
     * stays on the canvas. A press on the bar that stays within a few pixels folds the
     * window on release; one that travels past that drags it and does not fold it.
     *
     * What goes in it is clipped to the window's edges and scrolls when there is more of
     * it than fits. The content height is last frame's, so the bar appears on the frame
     * after the one that overflowed, and a window whose content changes every frame sizes
     * its thumb a frame behind.
     *
     * Pair every call with endWindow(), whatever it returned. A collapsed window returns
     * false and still has to be closed.
     *
     * @param title drawn in the title bar, and the window's id
     * @param area where the window's top left corner is, and its size
     * @param alpha what the window's background is drawn at, 1 for opaque
     * @return whether what goes in it should be drawn, false for a collapsed window
     **/
    bool window(const std::string& title, const v3d::type::geometry::Bound2D::Area& area, float alpha);
    void endWindow();

    /**
     * Open a region at a place the caller decides: a window with no title bar, which does not
     * move or fold. An app draws one as a panel that fills part of its own layout.
     *
     * What goes in it is clipped to its edges and scrolls as a window's does, and it takes the
     * cursor from what was drawn before it. Pair every call with endRegion().
     *
     * @param name the region's id, which is not drawn
     * @param area where the region's top left corner is, and its size
     * @param alpha what its background is drawn at, 0 to draw none
     **/
    void region(const std::string& name, const v3d::type::geometry::Bound2D::Area& area, float alpha);
    void endRegion();

    /**
     * One line of text at the pen.
     **/
    void text(const std::string& line);

    /**
     * One line of text at the pen, in a colour of its own, such as an axis's.
     **/
    void text(const std::string& line, const glm::vec4& colour);

    /**
     * An image at the pen, the size given, tinted by the colour. One shorter than a line is
     * centred down the line, so it sits level with text beside it.
     **/
    void image(const Image& picture, const glm::vec2& size, const glm::vec4& tint = glm::vec4(1.0F));

    /**
     * A line of text in the disabled-text colour, for secondary text.
     **/
    void textDisabled(const std::string& line);

    /**
     * Text broken at the spaces that do not fit the width the window leaves.
     **/
    void textWrapped(const std::string& line);

    /**
     * A line of text behind a bullet, indented past it.
     **/
    void bulletText(const std::string& line);

    /**
     * @return whether the button was clicked this frame, which is a press and a release
     *      that both landed on it
     **/
    bool button(const std::string& label);

    /**
     * A button the height of a line rather than of a bar, for one that sits in a row of
     * text.
     **/
    bool smallButton(const std::string& label);

    /**
     * How a button drawn from an icon looks, and what its tooltip says.
     **/
    struct IconLook final {
        Image icon;           /**< drawn in the middle at the dressing's icon size, or nothing when it is not valid **/
        std::string tooltip;  /**< what the button does, shown once the cursor rests on it, or empty for no tooltip **/
        std::string keys;     /**< the shortcut shown after the tooltip in secondary text, or empty for none **/
        bool on = false;      /**< filled as a checked toggle is, for a button whose action is under way **/
    };

    /**
     * A square button a bar high, drawn from an icon in the text colour.
     *
     * Once the cursor has rested on it for the dressing's tooltip delay, its tooltip is drawn
     * at end(), over everything else. The plate hangs just under the button, or above it where
     * it would leave the canvas. Moving along a row of such buttons shows each one's after the
     * quick delay. A press puts the tooltip away until the cursor moves. A layer with no clock
     * shows a tooltip at once.
     *
     * @param id the button's id within the scope
     * @param look its icon, its tooltip and whether it is on
     * @return whether it was clicked this frame
     **/
    bool iconButton(const std::string& id, const IconLook& look);

    /**
     * A row that spans the width, drawn highlighted when it is the selected one.
     * @return whether it was clicked
     **/
    bool selectable(const std::string& label, bool selected);

    /**
     * How a row of a tree sits: how deep it is, whether it folds, whether it is chosen, and the
     * icon it leads with.
     **/
    struct TreeRow final {
        unsigned int depth = 0;  /**< how many levels down, each indenting the row by a line **/
        bool* open = nullptr;    /**< read and written - whether what is beneath it shows, or null for a row with nothing beneath it **/
        bool selected = false;   /**< drawn on the selected tint **/
        Image icon;              /**< drawn before the label, or nothing when it is not valid **/
        glm::vec4 iconTint{1.0F};  /**< what the icon is tinted **/
        bool dimmed = false;     /**< the label in disabled text and the icon at half its alpha, as for something hidden **/
        Image end;               /**< drawn at the row's right end in secondary text, or nothing when it is not valid **/
        bool* endClicked = nullptr;  /**< written - whether a click landed on the end icon, or null **/
    };

    /**
     * A row of a tree that spans the width, indented by its depth. A row with something
     * beneath it has a mark before its label, pointing right while folded and down while open,
     * and a click on the mark folds or opens it. A row with an icon draws it between the mark's
     * place and the label, at the dressing's icon size or a line, whichever is smaller. An end
     * icon is drawn the same size in the last line of the row, and a click on it is its own,
     * such as a toggle of whether the row's item shows.
     *
     * @return whether the row was clicked anywhere but its mark and its end icon
     **/
    bool treeRow(const std::string& label, const TreeRow& row);

    /**
     * A semibold line that heads a group of rows. A heading given open folds the group: it
     * draws a tree row's mark before its label, and a click anywhere on it flips *open.
     *
     * @param label the heading's text, and its id
     * @param open read and written - whether the group shows, or null for a heading that does
     *        not fold
     * @return whether to draw the group: *open, or true for a heading that does not fold
     **/
    bool heading(const std::string& label, bool* open = nullptr);

    /**
     * An integer scrubbed by dragging across it.
     *
     * @param label drawn before the value, and the widget's id
     * @param value read and written; left alone when nothing dragged
     * @param low the least a drag sets the value to
     * @param high the most a drag sets the value to
     * @return whether the value changed this frame
     **/
    bool dragInt(const std::string& label, int* value, int low, int high);

    /**
     * A number scrubbed by dragging across it, or typed into after a click that does not drag.
     * The label is drawn at the left in secondary text and the value at the right.
     *
     * A drag starts once the press has travelled a few pixels, and moves the value by speed
     * for each pixel. A typed value is taken when the field gives up the keyboard, as a text
     * field does, unless escape gave it up or what was typed is not a finite number.
     *
     * @param label drawn at the left, and the widget's id
     * @param value read and written; left alone when nothing changed it
     * @param speed how far the value moves for each pixel the cursor travels
     * @return whether the value changed this frame
     **/
    bool dragFloat(const std::string& label, float* value, float speed);

    /**
     * How a number's field is dressed beyond its label and value.
     **/
    struct NumberLook final {
        std::optional<glm::vec4> labelColour;  /**< the label's colour in place of secondary text, such as an axis's **/
        std::string unit;                      /**< written straight after the value, so one set apart by a space starts with it **/
        std::optional<glm::vec4> edge;         /**< a rule down the field's left side, 2 pixels wide at a scale of 1, such as an axis's colour **/
    };

    /**
     * A number as the other dragFloat draws it, with its label in a colour of its own and its
     * unit after the value. A typed value is the number alone.
     **/
    bool dragFloat(const std::string& label, float* value, float speed, const NumberLook& look);

    /**
     * A filled track spanning the width, with a line of text over it.
     * @param fraction how full, clamped to 0..1
     * @param overlay the text centred over the track, or empty for none
     **/
    void progressBar(float fraction, const std::string& overlay);

    /**
     * A rule across the width, and the gap around it.
     **/
    void separator();

    /**
     * What a surface did with the cursor this frame, and where it is.
     **/
    struct Surface final {
        glm::vec2 min{ 0.0F };      /**< its top left corner **/
        glm::vec2 max{ 0.0F };      /**< its bottom right corner **/
        glm::vec2 cursor{ 0.0F };   /**< where the cursor is, inside it or not **/
        glm::vec2 pressAt{ 0.0F };  /**< where the press it holds went down **/
        bool hovered = false;       /**< the cursor is on it, and on nothing drawn over it **/
        bool pressed = false;       /**< a press went down on it this frame **/
        bool held = false;          /**< a press went down on it and has not come up **/
        bool released = false;      /**< the press it held came up this frame, wherever the cursor is **/
        float wheel = 0.0F;         /**< notches the wheel turned while the cursor was on it, away from the reader first **/
    };

    /**
     * A box the width of the row that draws nothing of its own, for a caller that draws into it
     * with fill(), line(), diamond() and textAt(), and acts on the cursor itself. A press that
     * goes down on it holds it until the press comes up, wherever the cursor goes.
     *
     * @param id the surface's id within the scope
     * @param height how tall it is
     **/
    Surface surface(const std::string& id, float height);

    /**
     * Draw a filled rectangle, clipped as the widgets around it are.
     **/
    void fill(const glm::vec2& min, const glm::vec2& max, const glm::vec4& colour);

    /**
     * Draw a straight line of a width, centred on the two points and with square ends.
     **/
    void line(const glm::vec2& from, const glm::vec2& to, float width, const glm::vec4& colour);

    /**
     * Draw a filled diamond: a square on its corner, reaching radius from its centre each way.
     **/
    void diamond(const glm::vec2& centre, float radius, const glm::vec4& colour);

    /**
     * Draw a line of text with its top left corner at a point, one line tall. It takes no place
     * in the row.
     **/
    void textAt(const std::string& line, const glm::vec2& at, const glm::vec4& colour);

    /**
     * Draw a filled disc, with a smoothed edge.
     **/
    void disc(const glm::vec2& centre, float radius, const glm::vec4& colour);

    /**
     * Draw a filled box inside an outline, with the dressing's rounded corners and the outline
     * as wide as the dressing's.
     **/
    void plate(const glm::vec2& min, const glm::vec2& max, const paint::Plate& colours);

    /**
     * Cut what is drawn until the matching unclip() to a box, inside whatever already clips it. A
     * widget cut from sight still answers the cursor.
     **/
    void clip(const glm::vec2& min, const glm::vec2& max);
    void unclip();

    /**
     * @return how wide a line of text is drawn, for a caller laying out widgets around it
     **/
    float measure(const std::string& line) const;

    /**
     * How wide the next widget should be, instead of the rest of the row.
     *
     * Only the next widget uses it, so it is set again before each one. Two scrubbers can
     * then share a row. It does not apply to a separator, which always spans the row.
     *
     * @param width in pixels, or nothing at all to go back to the rest of the row
     **/
    void nextItemWidth(float width);

    /**
     * @return how wide a row is from its margin to its right edge, which a widget given no width
     *         of its own fills. A caller dividing a row between widgets takes the spacing between
     *         them from it first
     **/
    float rowWidth() const noexcept;

    /**
     * @return how tall the next row can be and still end inside the window or region it is in,
     *         so a widget given that height fills the rest of it without making it scroll. 0
     *         outside a window, or when there is no room left
     **/
    float roomBelow() const noexcept;

    /**
     * Whether the cursor is over something this layer drew, or is dragging something it
     * drew.
     *
     * An app checks this before it acts on a click of its own, so that a press on a button
     * here does not also act on the scene behind it. input::Cursor's return values do the
     * same for the retained tree.
     *
     * Computed from what the previous frame found, the same way a widget's own hover is,
     * because an app calls this before it draws the current frame.
     **/
    bool capturing() const noexcept;

    /**
     * Claim a rectangle of the screen for the immediate ui, though it draws nothing there.
     *
     * For something another renderer draws, such as a modal backdrop over the whole viewport,
     * that should still stop a click reaching the scene below. The rectangle counts toward
     * capturing() exactly as a window does. It takes the cursor from everything drawn before
     * it, and a widget drawn after it inside it takes the cursor back. The result is one frame
     * behind.
     *
     * @param min the top left corner, in the canvas's pixels
     * @param max the bottom right corner
     **/
    void block(const glm::vec2& min, const glm::vec2& max);

    /**
     * A single line of text the user edits, drawn the width of the row.
     *
     * A press on it gives it the keyboard and puts the caret where the press landed. A
     * return, a tab, an escape or a press anywhere else gives the keyboard up, keeping what
     * was typed. A field that is not drawn for a frame gives it up too, and what was typed
     * since it was last drawn is lost.
     *
     * The label is the field's id, and is drawn in it in the placeholder colour while it is
     * empty and does not have the keyboard.
     *
     * @param label the field's id, and its placeholder
     * @param value read and written. A change the caller makes while the field holds the
     *        keyboard replaces what is being edited
     * @param limit how many bytes the value may hold, or zero for no limit. Typing past it
     *        is refused
     * @return whether the value changed this frame
     **/
    bool textField(const std::string& label, std::string* value, std::size_t limit = 0);

    /**
     * How a text field is dressed beyond its value and placeholder.
     **/
    struct FieldLook final {
        Image icon;             /**< drawn at the left in the placeholder's colour, or nothing when it is not valid **/
        bool labelled = false;  /**< the label drawn after the icon in secondary text, as a number's is, and not as a placeholder **/
        std::size_t limit = 0;  /**< how many bytes the value may hold, or zero for no limit **/
    };

    /**
     * A text field as the other textField draws it, led by an icon, by its label, or by both in
     * that order. The text and the caret start past them.
     **/
    bool textField(const std::string& label, std::string* value, const FieldLook& look);

    /**
     * A box that is ticked or not, with its label beside it.
     *
     * @param label drawn beside the box, and the widget's id
     * @param value read and written; flipped by a click
     * @return whether it was clicked this frame
     **/
    bool checkbox(const std::string& label, bool* value);

    /**
     * A number between two ends, set by pressing on the track or dragging along it.
     * itemFinished() is true on the frame the press comes up.
     *
     * @param label drawn on the track before the value, and the widget's id
     * @param value read and written; left alone when nothing is held on it
     * @param low the value at the left end of the track
     * @param high the value at the right end of the track
     * @return whether the value changed this frame
     **/
    bool sliderFloat(const std::string& label, float* value, float low, float high);

    /**
     * The chosen one of several items, which a click opens as a list under it.
     *
     * The box shows the label at its left, and the chosen item at its right before a drop
     * mark, so it reads as a field that opens a list.
     *
     * The list is drawn at end(), over everything else, and is not clipped to the window
     * the combo is in. A click on an item takes effect on the next frame's call, as a click
     * on a tab does at endTabBar(). A press anywhere outside the list closes it, and so does
     * a frame that does not draw the combo.
     *
     * @param label what the combo is for, drawn at its left, and its id
     * @param selected read and written - the index of the chosen item
     * @param items what the list offers, in order. An index outside it shows no item
     * @return whether the choice changed this frame
     **/
    bool combo(const std::string& label, int* selected, const std::vector<std::string>& items);

    /**
     * The space a colour is held in, and how it is drawn.
     **/
    struct ColourLook final {
        std::string space;  /**< the space's name, written in the picker, or empty to write none **/
        /**
         * Turns a colour of the space into the one drawn for it, in the display's own encoding as
         * a theme's colours are. Without it a colour is drawn as it is held.
         **/
        std::function<glm::vec3(const glm::vec3& colour)> shown{};
        float most = 1.0F;  /**< the largest a channel is set to. A larger one the caller passes is kept until it is edited **/
    };

    /**
     * A colour, drawn as its label and a swatch. A click on it opens a picker: a plane of
     * saturation and value, a strip of hue, and a number for each of red, green, blue, hue,
     * saturation and value.
     *
     * Every number is the colour's in the space it is held in, and hue, saturation and value are
     * worked out from those numbers. Only what is drawn goes through the look's conversion.
     *
     * The picker is drawn at end(), over everything else, and is not clipped to the window the
     * swatch is in. It opens under the swatch, or over it where it would leave the canvas. A
     * change takes effect on the next frame's call. itemFinished() is true on the frame that
     * takes the last change of a drag or of a number typed. A press anywhere outside the picker
     * closes it, and so do an escape while none of its numbers holds the keyboard, and a frame
     * that does not draw the swatch.
     *
     * @param label drawn at the left, and the widget's id. With an empty one the swatch fills
     *        the box
     * @param value read and written, in the space the look names
     * @param look the space and how its colours are drawn
     * @return whether the colour changed this frame
     **/
    bool colour(const std::string& label, glm::vec3* value, const ColourLook& look);

    /**
     * Whether the cursor is on the item just drawn, text and progress bars included, and
     * nothing drawn over it took the cursor. For a tooltip.
     *
     * Answers by the same one-frame-late rule every hover follows. A disabled widget
     * answers as text does, so a tooltip can say why it is disabled.
     **/
    bool itemHovered() const noexcept;

    /**
     * Whether an edit of the item just drawn ended this frame: a drag of a number or a slider was
     * let go, or a field gave up the keyboard. A caller that applies each change as it comes
     * records the whole edit as one change here.
     **/
    bool itemFinished() const noexcept;

    /**
     * Whether the field just drawn gave up the keyboard to a return this frame, as a line is
     * entered. itemFinished() is true then too.
     **/
    bool itemEntered() const noexcept;

    /**
     * Whether the field just drawn holds the keyboard, once this frame's input has reached it.
     **/
    bool itemTyping() const noexcept;

    /**
     * Give the keyboard to the next text field drawn this frame, as a console keeps it for the
     * line after one is entered. A frame that draws no field lets the request go.
     **/
    void focusNext() noexcept;

    /**
     * A key went down. A text field that holds the keyboard edits its line with it. With no
     * field typing, an escape closes an open colour picker.
     *
     * Keys arrive between frames, as the app's event loop sees them, so the edit lands on
     * the line the layer keeps and reaches the caller's string when the field is next drawn.
     *
     * @param key the name api/input gives it
     * @param shifted whether a shift key is held, which selects as the caret moves
     * @param controlled whether a control key is held, for cut, copy, paste and select all
     * @return whether a field took it, in which case it does not reach the app's bindings.
     *      A field takes every key that composes text, so a letter typed into it does not
     *      also fire a command
     **/
    bool press(std::string_view key, bool shifted = false, bool controlled = false);

    /**
     * Characters the platform composed, put in at the caret of the field that holds the
     * keyboard.
     *
     * @return whether a field took them. Characters past the field's limit are taken and
     *      dropped
     **/
    bool typed(std::string_view utf8);

    /**
     * Characters an input method is composing, shown at the caret of the field that holds the
     * keyboard until they are typed in. An empty string ends the composition.
     *
     * @return whether a field took them
     **/
    bool composing(std::string_view utf8);

    /**
     * Whether a text field holds the keyboard. While it does, the platform's text input
     * should be on, and keys go to press() and typed() before they reach any binding.
     **/
    bool typing() const noexcept;

    /**
     * What is called when typing() changes, with what it changed to.
     **/
    typedef entt::sigh<void(bool typing)> Typing;

    /**
     * Where a listener connects to be told when typing() changes. shell::Keyboard listens here
     * to turn the platform's text input on and off. Each listener releases the connection it is
     * given before this layer goes, which removes that listener and no other.
     **/
    entt::sink<Typing> onTyping();

    /**
     * The clipboard a text field's cut, copy and paste read and write. Without one, a copy
     * and a paste do nothing and a cut leaves the text in place.
     **/
    void clipboard(const input::Clipboard& clipboard);

    /**
     * Put the next widget beside the last one rather than under it.
     **/
    void sameLine();

    /**
     * Draw everything until endDisabled() dimmed and unresponsive. The scopes nest, so a
     * disabled section inside a disabled section stays disabled after the inner one ends.
     **/
    void beginDisabled();
    void endDisabled();

    /**
     * Tell two widgets with the same label apart, by pushing something they do not share
     * onto the id stack.
     **/
    void pushId(const std::string& id);
    void pushId(int id);
    void popId();

    /**
     * Open a strip of tabs. The strip takes a row of its own, so what a selected tab holds
     * is drawn under the whole strip rather than beside the next tab.
     *
     * The strip is a recess across the row, in the dressing's `tab` colour, and its tabs share
     * the row's width evenly. The chosen tab is raised to the `chosen` colour and set semibold.
     * The shares come from how many tabs the strip held last frame, so a strip drawn for the
     * first time sizes each tab to its label.
     *
     * @return true, so that the call reads like the ones it wraps
     **/
    bool tabBar(const std::string& id);

    /**
     * One tab of the open strip.
     *
     * A click on a tab takes effect at endTabBar(), so the frame that switches tabs still
     * reports the tab that was selected when it began. Without that, both the old tab
     * and the new one would draw what they hold on the frame between them.
     *
     * @return whether this is the selected tab, and so whether to draw what it holds
     **/
    bool tab(const std::string& label);
    void endTabBar();

    /**
     * Open a table of a fixed number of columns. Name each with column() before the first
     * headerRow() or nextRow().
     *
     * A table given a height scrolls its own rows: it clips to that height, keeps its own
     * scroll offset across frames and draws its own bar down its right. Its header row is
     * drawn once above the region rather than in it. The wheel turns the innermost scrolling
     * region under the cursor, so a table inside a window takes the wheel from the window.
     * A table given no height is as tall as its rows and scrolls with whatever holds it.
     *
     * The room a bar would take is reserved whether or not there is anything to scroll,
     * so the columns of a table that gains a row do not re-flow.
     *
     * The shape is how many columns the table has, and how tall it is, or zero to be as tall
     * as its rows.
     **/
    struct TableShape {
        unsigned int columns = 1;
        float height = 0.0F;
    };

    bool table(const std::string& id, const TableShape& shape);

    /**
     * Name a column and say how wide it is. A width of zero shares out what the other
     * columns left.
     **/
    void column(const std::string& label, float width);

    /**
     * Draw the header row - the column names on a band of their own.
     *
     * In a table that scrolls, the band is drawn above the scrolled region, not in it. The
     * rows pass under the band.
     **/
    void headerRow();

    /**
     * Start a row, at the first column.
     **/
    void nextRow();

    /**
     * Move to the next column of the row being written.
     **/
    void nextColumn();
    void endTable();

 private:
    /**
     * How far a scrub moves the value for each pixel the cursor travels. One unit per pixel is
     * too fast to land on a number by hand and too slow to cross a wide range; a quarter is a
     * compromise between the two.
     **/
    static constexpr float scrubRate = 0.25F;
    /**
     * The most units one frame's drag may move a value. A larger step is not a hand on a mouse, and
     * is ignored.
     **/
    static constexpr int32_t scrubLimit = 1000000;
    /**
     * The side of the square a bullet is drawn in, as a fraction of a row.
     **/
    static constexpr float bulletScale = 0.28F;
    /**
     * How many segments a bullet is drawn with.
     **/
    static constexpr unsigned int bulletSides = 8;
    /**
     * How far a tree row's fold mark reaches from its middle, and how thick its strokes are, as
     * fractions of a line.
     **/
    static constexpr float foldScale = 0.18F;
    static constexpr float foldWidth = 0.08F;
    /**
     * How far into its box a checkbox's tick is inset, as a fraction of the box's side.
     **/
    static constexpr float tickInset = 0.25F;
    /**
     * How wide the drop mark at the right end of a combo is, as a fraction of a row.
     **/
    static constexpr float comboMark = 0.4F;
    /**
     * How far a tab under the cursor is raised toward the chosen tab's colour, from 0 for not
     * at all to 1 for all the way.
     **/
    static constexpr float hoverLift = 0.5F;
    /**
     * How far a press on a title bar has to travel before it moves the window instead of
     * folding it. Wide enough that a hand resting on the button does not drag,
     * and narrow enough that a move that was meant is never read as a fold.
     **/
    static constexpr float dragThreshold = 3.0F;
    /**
     * How opaque the swatch of a disabled colour is.
     **/
    static constexpr float disabledSwatch = 0.5F;
    /**
     * The side of a picker's plane, in lines, and how many quads its side and its hue strip are
     * cut into.
     **/
    static constexpr float pickerSide = 8.0F;
    static constexpr unsigned int planeCells = 12;
    static constexpr unsigned int hueCells = 24;
    /**
     * How far the mark on a picker's plane reaches from its middle, as a fraction of a line.
     **/
    static constexpr float markReach = 0.25F;
    /**
     * The whole circle of hue, in degrees.
     **/
    static constexpr float wholeHue = 360.0F;
    /**
     * How far a drag moves a channel for each pixel, as a fraction of its range.
     **/
    static constexpr float channelSpeed = 0.005F;

    /**
     * Draw the open picker, close it when its swatch was not drawn, and open the one whose swatch
     * was clicked.
     **/
    void endPicker();

    /**
     * Draw the open picker over everything, and keep the edit it makes for its swatch.
     **/
    void drawPicker();

    /**
     * Close the open picker, ending an edit that is under way.
     **/
    void closePicker();

    /**
     * Draw a picker's plane and its strip of hue, and pick where the cursor drags.
     * @return whether a drag of either was let go this frame
     **/
    bool pickPlane(float side);

    /**
     * Draw a picker's numbers, and take what is dragged or typed.
     * @return whether an edit of one ended this frame
     **/
    bool pickChannels();

    /**
     * Draw a tree row's fold mark centred on a point, pointing down while open and right while
     * folded.
     **/
    void foldMark(const glm::vec2& centre, bool open, const glm::vec4& ink);

    std::unique_ptr<immediate::Context> context_;
};

};  // namespace v3d::ui
