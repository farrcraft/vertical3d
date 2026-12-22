/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/control/Panel.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <boost/shared_ptr.hpp>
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
 * click selects an item that is not selected, deselects one that is, and leaves the rest.
 *
 * A mesh item whose geometry other items show as well is shared, and its row says by how many
 * items, itself among them, since an edit of the geometry changes each of them.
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
     * One row the outliner shows.
     **/
    struct Row final {
        boost::shared_ptr<scene::item::Item> item;
        unsigned int depth = 0;
        bool parent = false;   /**< whether it has children, so it can be folded **/
        bool open = false;     /**< whether its children are shown **/
        std::size_t sharing = 0;  /**< how many items show a mesh item's geometry, itself among them, or 0 for another kind **/
    };

    /**
     * @return what a row calls an item: its name, or its kind when it has none
     **/
    static std::string label(const scene::item::Item& item);

    /**
     * @return what a row shows: its item's label, and for a shared mesh how many items share it,
     *         as "Cube (shared by 3)"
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
     * @return the mark of a kind of item: a camera in grey, a light in yellow, a mesh in orange,
     *         a curve in green and a group in a darker grey
     **/
    static Mark mark(scene::item::Item::Kind kind);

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
     * The rows of a scene, in the order they are shown.
     *
     * @param filter the words a shown item's label holds, or empty for every item
     * @param folded the document ids of the items whose children are hidden. The filter opens
     *        every row it shows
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
    };

    /**
     * The colours each kind's icon is tinted.
     **/
    static constexpr glm::vec4 MESH{ 0.894F, 0.565F, 0.290F, 1.0F };
    static constexpr glm::vec4 CAMERA{ 0.788F, 0.800F, 0.824F, 1.0F };
    static constexpr glm::vec4 LIGHT{ 0.878F, 0.761F, 0.290F, 1.0F };
    static constexpr glm::vec4 CURVE{ 0.447F, 0.690F, 0.322F, 1.0F };
    static constexpr glm::vec4 GROUP{ 0.608F, 0.631F, 0.667F, 1.0F };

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
    };

    /**
     * Add the rows of an item and everything beneath it that is shown.
     * @return whether the item is shown
     **/
    static bool gather(const Walk& walk, const boost::shared_ptr<scene::item::Item>& item, unsigned int depth, std::vector<Row>* into);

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
    // the scene an outliner drawn into its area lists
    boost::shared_ptr<scene::Scene> source_;
    Adding adding_;
};

};  // namespace v3d::editor::control
