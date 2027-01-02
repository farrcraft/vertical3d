/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/control/deform/Record.h>
#include <vertical3d/src/control/figure/Edits.h>
#include <vertical3d/src/control/figure/Record.h>
#include <vertical3d/src/control/Panel.h>
#include <vertical3d/src/control/shading/NameField.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenSlots.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control {

/**
 * The outliner: an editor that lists the scene's items as the tree their parents make, under a
 * filter led by a magnifier, and selects the item a row is clicked on.
 *
 * Every item sits under a Scene row at the root, which folds them all and selects nothing. A row
 * shows an icon for its item's kind, tinted the kind's colour, and the item's name, or its kind
 * when it has none. Siblings come in the scene's order.
 * An item with children can be folded, which hides everything beneath it. The filter keeps the
 * items whose shown name holds every word of it, ignoring case, along with their ancestors so
 * that each is shown where it sits, and opens every row it keeps. Each outliner keeps its own
 * filter and folds while the editor runs, and neither is saved.
 *
 * A click selects the item and nothing else. While the select tool adds to the selection, a
 * click selects an item that is not selected, deselects one that is, and leaves the rest. A click
 * on a joint's icon does so for the joint and every joint beneath it, so that the icon of the
 * topmost one selects the whole skeleton.
 *
 * A mesh item whose geometry other items show as well is shared, and its row says by how many
 * items, itself among them, since an edit of the geometry changes each of them.
 *
 * An item that constraints pose says so after its name, by the constraint's name or by how many
 * there are.
 *
 * A mesh item holds its deformers, in the order they run and before the items beneath it. The eye
 * of one is open while it is on, and a click on the eye switches it. A click on its row selects
 * the mesh.
 *
 * A joint of a cut-out figure holds the slots on it, the front of the draw order first and before
 * the joints beneath it. A slot holds what it can show, with an open eye on what it does. The
 * figure's skins are under a Skins row after its joints, with an open eye on the one it wears. A
 * click on a slot or on what it shows chooses the slot and selects its joint, as a click on a part
 * in a view does. A click on a skin selects the figure. A slot dragged onto another joint of its
 * figure goes to that joint, and its parts stay where they are.
 *
 * A second click on a row soon after the first turns its label into a field for its name. That is
 * so of every item, deformer, slot, attachment and skin.
 *
 * The scene's materials are listed under a Materials row of their own, beneath the tree, in the
 * order of their names. The filter keeps those whose name holds every word of it. A click on one
 * selects nothing, and a scene with no material has no such row.
 *
 * Each item's row ends in an eye, open while the item itself is shown in the views and closed
 * while it is hidden. A click on the eye is handed to whoever asked, which hides or shows the
 * item. A row whose item does not show in the views, by its own flag or a parent's, is dimmed.
 **/
class Outliner final : public Panel {
 public:
    /**
     * The kind of an outliner editor.
     **/
    static constexpr std::string_view KIND = "outliner";

    /**
     * How soon after a click on a row, in seconds, another on the row renames it.
     **/
    static constexpr double TWICE = 0.4;

    /**
     * One row the outliner shows: an item's, or that of a record of a figure or of a deformer.
     **/
    struct Row final {
        boost::shared_ptr<scene::item::Item> item;  /**< the item, or the figure that has the record or the mesh that has the deformer **/
        unsigned int depth = 0;
        bool parent = false;   /**< whether it has children, so it can be folded **/
        bool open = false;     /**< whether its children are shown **/
        std::optional<figure::Record> record{};  /**< the record, or nothing for another row **/
        std::optional<deform::Record> deformer{};  /**< the deformer, or nothing for another row **/
        bool hidden = false;  /**< whether the views do not show what it names, or show nothing of what it does **/
        std::size_t sharing = 0;  /**< how many items show a mesh item's geometry, itself among them, or 0 for another kind **/
        std::vector<std::string> posing{};  /**< the constraints that pose an item, in their order, without those that are off or idle **/
    };

    /**
     * @return what a row calls an item: its name, or its kind when it has none
     **/
    static std::string label(const scene::item::Item& item);

    /**
     * @return what a row shows: its record's or its deformer's name, or its item's label. For a
     *         shared mesh that has how many items share it, as "Cube (shared by 3)". For an item
     *         that constraints pose it has which one, as "Cup (posed by Held)", or how many
     **/
    static std::string text(const Row& row);

    /**
     * What a row shows before its label: an icon's source, and the colour it is tinted.
     **/
    struct Mark final {
        std::string icon;
        glm::vec4 colour{ 1.0F };
    };

    /**
     * The mark of a kind of item. A camera is in grey, a light in yellow, a mesh in orange and a
     * curve in green. A figure is in violet, a joint in blue and a group in a darker grey.
     **/
    static Mark mark(scene::item::Item::Kind kind);

    /**
     * @return the mark of a row: its item's, its deformer's, or its record's, which is in violet
     *         as a figure is
     **/
    static Mark mark(const Row& row);

    /**
     * @return the mark of the Scene row
     **/
    static Mark sceneMark();

    /**
     * What gives the image an icon's source resolves to.
     **/
    using Icons = std::function<v3d::ui::Image(const std::string& source)>;

    /**
     * Resolve the rows' icons, the eyes and the filter's magnifier through this. With none,
     * nothing shows an icon, and no eye can be clicked.
     **/
    void icons(const Icons& resolve);

    /**
     * What is told of a click on an item's eye.
     **/
    using Eye = std::function<void(const boost::shared_ptr<scene::item::Item>& item)>;

    /**
     * Be told of each click on an item's eye.
     **/
    void eye(const Eye& clicked);

    /**
     * What makes the changes the rows ask for but an item's eye. With none, no row can be renamed,
     * no slot dragged, and no eye of a figure's record or of a deformer clicked.
     * @return what changes the figures' records, which another panel can share. It remembers what
     *         each hidden slot showed
     **/
    boost::shared_ptr<figure::Edits> edits(const boost::shared_ptr<document::Document>& document, const figure::Edits::Report& report);

    /**
     * Choose slots in these, which the commands and the select tool share.
     **/
    void slots(const boost::shared_ptr<selection::ChosenSlots>& slots);

    /**
     * What gives the time in seconds, on a clock that never goes back.
     **/
    using Now = std::function<double()>;

    /**
     * Tell two clicks on a row from a rename by this clock, in place of the system's.
     **/
    void clock(const Now& now);

    /**
     * The rows of a scene, in the order they are shown.
     *
     * @param filter the words a shown item's label holds, or empty for every item
     * @param folded the document ids of the items whose rows beneath are hidden, and of slots. A
     *        figure's skins are hidden by its id made negative. The filter opens every row it shows
     **/
    static std::vector<Row> rows(const scene::Scene& scene, const std::string& filter, const std::set<std::int64_t>& folded);

    /**
     * The materials of a scene an outliner lists, in the order they are shown.
     *
     * @param filter the words a shown material's name holds, or empty for every material
     **/
    static scene::Materials materials(const scene::Scene& scene, const std::string& filter);

    /**
     * Draw one outliner editor into a region of the window, and select what a click asks for.
     *
     * @param editor the editor's id, which keeps its filter and folds apart from another's
     * @param adding whether a click adds to the selection
     **/
    void draw(v3d::ui::Immediate* ui, scene::Scene* scene, std::size_t editor, const glm::vec4& region, bool adding);

    /**
     * What says whether a click adds to the selection.
     **/
    using Adding = std::function<bool()>;

    /**
     * List this scene when an outliner is drawn into its area, and ask this whether a click adds
     * to the selection. With no scene, nothing is drawn there.
     **/
    void source(const boost::shared_ptr<scene::Scene>& scene, const Adding& adding);

    /**
     * Draw one outliner into the region its area gives it.
     **/
    void draw(const Drawn& drawn) override;

    /**
     * Drop an editor's filter and folds.
     **/
    void forget(std::size_t editor) override;

 private:
    /**
     * What one outliner editor keeps between frames.
     **/
    struct State final {
        std::string filter;
        std::set<std::int64_t> folded;
        bool sceneFolded = false;
        bool materialsFolded = false;
        std::int64_t clicked = 0;       /**< the key of the row clicked last, or 0 for none **/
        double clickedAt = 0.0;
        std::int64_t renaming = 0;      /**< the key of the row whose name is being typed, or 0 for none **/
        bool focus = false;             /**< whether that row's field is to be given the keyboard **/
        shading::NameField name;
        std::int64_t over = 0;          /**< the document id of the joint a slot is dragged over, or 0 for none **/
    };

    /**
     * The colours each kind's icon is tinted.
     **/
    static constexpr glm::vec4 MESH{ 0.894F, 0.565F, 0.290F, 1.0F };
    static constexpr glm::vec4 CAMERA{ 0.788F, 0.800F, 0.824F, 1.0F };
    static constexpr glm::vec4 LIGHT{ 0.878F, 0.761F, 0.290F, 1.0F };
    static constexpr glm::vec4 CURVE{ 0.447F, 0.690F, 0.322F, 1.0F };
    static constexpr glm::vec4 LATTICE{ 0.365F, 0.686F, 0.718F, 1.0F };
    static constexpr glm::vec4 GROUP{ 0.608F, 0.631F, 0.667F, 1.0F };
    static constexpr glm::vec4 JOINT{ 0.396F, 0.647F, 0.890F, 1.0F };
    static constexpr glm::vec4 FIGURE{ 0.690F, 0.553F, 0.902F, 1.0F };

    /**
     * @return the image a mark's icon resolves to, or an unset one with no way to resolve it
     **/
    v3d::ui::Image image(const Mark& mark) const;

    /**
     * What a walk of the tree is asked for: the filter's words, and the items folded.
     **/
    struct Walk final {
        const scene::Scene& scene;
        const std::vector<std::string>& words;
        const std::set<std::int64_t>& folded;
        // how many mesh items show each geometry
        const std::map<const v3d::brep::BRep*, std::size_t>& sharing;
        // the names of the constraints that pose each item, by its document id
        const std::map<std::int64_t, std::vector<std::string>>& posing;
    };

    /**
     * Add the rows of an item and everything beneath it that is shown.
     * @return whether the item is shown
     **/
    static bool gather(const Walk& walk, const boost::shared_ptr<scene::item::Item>& item, unsigned int depth, std::vector<Row>* into);

    /**
     * Add the rows of a mesh item's deformers that are shown.
     **/
    static void gatherDeformers(const Walk& walk, const boost::shared_ptr<scene::item::Mesh>& mesh, unsigned int depth, std::vector<Row>* into);

    /**
     * Add the rows of the slots on a joint of a figure, or of a figure's skins, that are shown.
     **/
    static void gatherSlots(const Walk& walk, const scene::item::Item& joint, unsigned int depth, std::vector<Row>* into);
    static void gatherSkins(const Walk& walk, const boost::shared_ptr<scene::item::flat::Figure>& owner, unsigned int depth, std::vector<Row>* into);

    /**
     * Add a row and those beneath it, when the filter keeps the row or one of them.
     * @param below the rows beneath it that are shown while it is open
     * @return whether the row is shown
     **/
    static bool place(const Walk& walk, Row row, const std::string& label, const std::vector<Row>& below, std::vector<Row>* into);

    /**
     * @return what tells a row from every other: its item's document id, its record's or its
     *         deformer's, and for a figure's skins the figure's made negative
     **/
    static std::int64_t key(const Row& row);

    /**
     * What a drag of a slot's row does this frame.
     **/
    struct Drag final {
        std::optional<Row> slot;                            /**< the slot dragged, or nothing **/
        bool released = false;                              /**< whether it is let go **/
        boost::shared_ptr<scene::item::flat::Joint> over;   /**< the 2D joint whose row the cursor is on, or null **/
        glm::vec2 cursor{ 0.0F };
    };

    /**
     * Draw a row, and do what a click on it asks for.
     **/
    void drawRow(v3d::ui::Immediate* ui, scene::Scene* scene, const Row& row, const glm::vec4& region, bool adding, State* state, Drag* drag);

    /**
     * Do what a click on a row's eye asks for.
     **/
    void toggle(const Row& row) const;

    /**
     * Give what a row names another name.
     **/
    void rename(const Row& row, const std::string& name) const;

    /**
     * Draw a field for the name of a row in the row's place, and rename it when the typing ends.
     **/
    void drawName(v3d::ui::Immediate* ui, const Row& row, State* state) const;

    /**
     * Follow the press on the row of a slot or of a joint, which a slot can be dragged from or
     * dropped on.
     * @return whether the press is on the icon of a joint of either kind
     **/
    bool follow(v3d::ui::Immediate* ui, const Row& row, const glm::vec4& region, Drag* drag) const;

    /**
     * Mark the joint a slot is dragged over, and put the slot on it when it is let go.
     **/
    void drop(v3d::ui::Immediate* ui, const Drag& drag, State* state) const;

    /**
     * Select what a row names, as a click on it does.
     **/
    void choose(scene::Scene* scene, const Row& row, bool adding) const;

    /**
     * Select a joint and every joint of its kind beneath it, as a click on its icon does. While
     * adding, they are deselected when all are selected already, and the rest is left alone.
     **/
    void chooseBranch(scene::Scene* scene, const boost::shared_ptr<scene::item::Item>& top, bool adding) const;

    /**
     * @return whether what a row names is selected
     **/
    bool chosen(const Row& row) const;

    /**
     * Whether a label holds each of a filter's words, ignoring case.
     **/
    static bool holds(const std::string& label, const std::vector<std::string>& words);

    /**
     * Draw the Materials row and the rows beneath it, or nothing for a scene with no material.
     **/
    static void drawMaterials(v3d::ui::Immediate* ui, const scene::Scene& scene, State* state);

    std::map<std::size_t, State> states_;
    Icons icons_;
    Eye eye_;
    boost::shared_ptr<document::Document> document_;
    figure::Edits::Report report_;
    boost::shared_ptr<figure::Edits> edits_;
    boost::shared_ptr<selection::ChosenSlots> slots_ = boost::make_shared<selection::ChosenSlots>();
    Now now_;
    // the scene an outliner drawn into its area lists
    boost::shared_ptr<scene::Scene> source_;
    Adding adding_;
};

};  // namespace v3d::editor::control
