/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "AreaLayout.h"
#include "Shading.h"
#include "ViewPort.h"

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::view {

/**
 * The viewports of an area layout: one for each viewport editor the layout holds, made when the
 * editor first appears and dropped when it goes.
 *
 * A viewport lasts as long as its editor, whether or not its area shows it, so a view keeps its
 * camera and its display while another tab is chosen. The views shown are the viewports their
 * areas show, each given where its area's editor draws, under any strip of tabs.
 **/
class AreaViews final {
 public:
    /**
     * The kind of a viewport editor.
     **/
    static constexpr std::string_view KIND = "viewport";

    /**
     * What a viewport editor saves of itself in its layout. The editor's state is read into this
     * and written back from it, so the keys a saved layout holds are written here alone. A view
     * is made from it, and a change to the view is written back into it, so the view's tab and a
     * saved layout show the view as it is.
     **/
    struct State final {
        /**
         * The camera profile the view shows, SCENE_CAMERA when it follows the scene's camera, or
         * empty when the state names none.
         **/
        std::string camera;
        /** The scene camera the view looks through, by its document id, or 0 for none. **/
        std::int64_t through = 0;
        /** Whether a move of the view moves the camera it looks through. **/
        bool locked = false;
        Shading shading = Shading::Smooth;
        /** How many screen pixels each pixel of a rendered picture covers, 1 to MOST_PIXELS. **/
        unsigned int pixelSize = 1;

        /** The largest pixel size a state can give a view's rendered picture. **/
        static constexpr unsigned int MOST_PIXELS = 16;

        /**
         * @return the state an editor saves, its kind left out. An entry missing or of the wrong
         *         type takes the default, and a pixel size is held between 1 and MOST_PIXELS.
         **/
        static State of(const boost::json::object& state);

        /**
         * @return the state of a new viewport editor, its kind included, showing a camera profile
         **/
        static boost::json::object made(std::string_view camera = ViewPort::FREE_VIEW);

        /**
         * Show a camera profile from its own place: the view looks through no scene camera, and
         * is not locked to one.
         **/
        void show(std::string_view profile);

        /**
         * Write every entry into the state of an editor of a layout. An empty camera is left out.
         **/
        void write(AreaLayout* layout, std::size_t editor) const;
    };

    /**
     * A viewport, never null, or why an editor's state cannot be shown.
     **/
    using Made = std::expected<boost::shared_ptr<ViewPort>, v3d::type::Failure>;

    /**
     * Makes the viewport for an editor.
     **/
    using Make = std::function<Made(const AreaLayout::Editor& editor)>;

    AreaViews(const boost::shared_ptr<AreaLayout>& layout, const Make& make);

    /**
     * Make a viewport for each viewport editor that has none, drop those of editors that are
     * gone, and give each view shown where its area's editor draws. Call it after any change to
     * the layout. An editor whose view cannot be made has none, and the others are still made.
     *
     * @return nothing, or why the first editor with no viewport has none
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> sync();

    /**
     * @return the views shown, in the order of their areas
     **/
    const std::vector<boost::shared_ptr<ViewPort>>& shown() const noexcept;

    /**
     * @return the view an area shows, or null when it shows another kind of editor
     **/
    boost::shared_ptr<ViewPort> of(std::size_t area) const;

    /**
     * @return the view of an editor, or null when it has none
     **/
    boost::shared_ptr<ViewPort> editor(std::size_t id) const;

    const boost::shared_ptr<AreaLayout>& layout() const noexcept;

 private:
    boost::shared_ptr<AreaLayout> layout_;
    Make make_;
    // keyed by the editor's id
    std::map<std::size_t, boost::shared_ptr<ViewPort>> views_;
    std::vector<boost::shared_ptr<ViewPort>> shown_;
};

};  // namespace v3d::editor::view
