/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Image.h>

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::ui {

class Component;
class Interface;

namespace style {
class Theme;
};  // namespace style

/**
 * Turns the images a ui names into images to draw: the image properties of its themes, and
 * the image of every icon, button, menu and menu item its containers hold.
 *
 * The library neither reads an image nor uploads one, and never interprets a source name. An
 * app resolves the source through its own asset manager and renderer, and passes the function
 * that does it here. The result can be part of a texture, so an app can serve many images out
 * of one sprite sheet. A bare handle converts to the whole of its texture.
 *
 * Resolving is a separate pass from Interface::load(), because an app has a renderer to upload
 * through only after the window is up, and a document can be loaded without anything being
 * drawn. Each image is resolved from the name it holds now, so resolving again picks up an
 * icon whose source() has changed. A source that does not resolve leaves what named it as it
 * was, and is returned for the app to report.
 **/
class Images final {
 public:
    /**
     * How a named image becomes something to draw.
     *
     * @return the image, or an unset one when the source could not be resolved
     **/
    typedef std::function<v3d::ui::Image(const std::string& source)> Resolve;

    /**
     * What one pass resolved, and what it could not.
     **/
    struct Pass final {
        std::size_t resolved = 0;             /**< how many sources were resolved to a set image **/
        std::vector<std::string> unresolved;  /**< each source that was not, once for each place naming it **/
    };

    /**
     * @param resolve what turns a source into an image. An empty function resolves nothing
     **/
    explicit Images(const Resolve& resolve);

    /**
     * Resolve every image a ui names: its themes first, then everything in its containers.
     **/
    [[nodiscard]] Pass resolve(const Interface& ui) const;

    /**
     * Resolve one component's image and those of everything it holds, as an app does for the
     * one component it has just pointed at a different source, without resolving the whole ui
     * again. A null component resolves nothing.
     **/
    [[nodiscard]] Pass resolve(const boost::shared_ptr<Component>& component) const;

 private:
    /**
     * Resolve the image properties of one theme.
     **/
    void themed(const style::Theme& theme, Pass* pass) const;

    /**
     * Resolve one component's image and those of the items it holds.
     **/
    void held(const boost::shared_ptr<Component>& component, Pass* pass) const;

    /**
     * Resolve the image a component names itself, not those of the items it holds.
     **/
    void own(const boost::shared_ptr<Component>& component, Pass* pass) const;

    /**
     * Resolve one source and write the whole result onto what named it, so that resolving
     * again restores the texture region as well as the texture. A target that names no image
     * is left alone and counted nowhere, since most components name none.
     *
     * @param source the image named, or empty when nothing is named
     * @param target anything with an image(Image) setter, such as an icon or a button
     **/
    template <typename T>
    void apply(const std::string& source, const boost::shared_ptr<T>& target, Pass* pass) const;

    Resolve resolve_;
};

};  // namespace v3d::ui
