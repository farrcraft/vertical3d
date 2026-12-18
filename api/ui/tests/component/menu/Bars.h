/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/event/Context.h>
#include <api/event/Event.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/type/geometry/Bound2D.h>
#include <api/ui/Component.h>
#include <api/ui/component/Taken.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/component/menu/Type.h>
#include <api/ui/input/Command.h>
#include <api/ui/paint/ComponentRenderer.h>
#include <api/ui/tests/support/Typeset.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/optional.hpp>
#include <boost/shared_ptr.hpp>
#include <entt/entt.hpp>
#include <glm/vec2.hpp>

/**
 * What the menu bar's cases share: a bar drawn onto a canvas with typeset text, the commands it
 * sends, and a bar of two menus to drive.
 **/
namespace v3d::ui::menubar {

/**
 * A fixed width per character, so a label's width is predictable.
 **/
constexpr float characterWidth = 10.0F;

/**
 * A line the ui drew.
 **/
using Written = v3d::ui::typeset::Written;

/**
 * The dispatcher, the events sent to it, and the bar they came from, all of which have to
 * outlive each other in that order.
 **/
struct Fixture final {
    Fixture() :
        dispatcher(boost::make_shared<entt::dispatcher>()),
        context(boost::make_shared<v3d::event::Context>("test")),
        bar(boost::make_shared<v3d::ui::component::menu::Bar>()),
        renderer(v3d::ui::typeset::body(&written)) {
        dispatcher->sink<v3d::event::Event>().connect<&Fixture::receive>(*this);
        canvas.resize(glm::uvec2(800, 600));
    }

    void receive(const v3d::event::Event& event) {
        sent.push_back(event.str());
        const boost::optional<v3d::event::EventData> data = event.data();
        carried.push_back(data && std::holds_alternative<std::string>(*data) ? std::get<std::string>(*data) : std::string());
    }

    /**
     * An item bound to "test::<name>", or to nothing when the name is empty.
     **/
    /** What an item shows, and the name of the command it is bound to. **/
    struct Labelled {
        std::string label;
        std::string name;
    };

    boost::shared_ptr<v3d::ui::component::menu::Item> item(v3d::ui::component::menu::ItemType type, const Labelled& spec) {
        boost::shared_ptr<v3d::ui::component::menu::Item> made =
            boost::make_shared<v3d::ui::component::menu::Item>(type, spec.label);
        if (!spec.name.empty()) {
            made->event(v3d::event::Event(spec.name, context));
        }
        return made;
    }

    boost::shared_ptr<v3d::ui::component::menu::Menu> menu() {
        return boost::make_shared<v3d::ui::component::menu::Menu>(dispatcher);
    }

    /**
     * Draw the bar, which is also what lays it out.
     **/
    void draw() {
        written.clear();
        canvas.clear();
        renderer.draw(&canvas, bar);
    }

    /**
     * Press the bar as input::Cursor does, and send a key to it as input::Keys does. The bar
     * chooses an item, and the item's command is sent by the rule every component's is.
     *
     * @return whether the bar took the press or the key
     **/
    bool press(const glm::vec2& point) const {
        return routed(bar->press(point));
    }

    bool key(std::string_view name) const {
        return routed(bar->key(name));
    }

    bool routed(const v3d::ui::component::Taken& taken) const {
        v3d::ui::input::send(dispatcher.get(), v3d::ui::input::command(taken.chosen));
        return taken.taken;
    }

    /**
     * The middle of a component. A test clicks a component there.
     **/
    static glm::vec2 centre(const v3d::ui::Component& component) {
        return component.position() + component.size() * 0.5F;
    }

    /**
     * The middle of a menu's label in the strip, which the bar holds rather than the menu.
     **/
    glm::vec2 label(std::size_t index) const {
        const v3d::type::geometry::Bound2D bounds = bar->bound(index);
        return bounds.position() + bounds.size() * 0.5F;
    }

    boost::shared_ptr<entt::dispatcher> dispatcher;
    boost::shared_ptr<v3d::event::Context> context;
    boost::shared_ptr<v3d::ui::component::menu::Bar> bar;
    v3d::render::realtime::canvas::Canvas canvas;
    std::vector<Written> written;
    std::vector<std::string> sent;
    std::vector<std::string> carried;  // the text each event sent carried, or empty
    v3d::ui::paint::ComponentRenderer renderer;
};

/**
 * A bar of two menus: "File" holding an action and a checked item, and "View" holding a
 * submenu that holds one action.
 **/
inline void build(Fixture* fixture) {
    const boost::shared_ptr<v3d::ui::component::menu::Menu> file = fixture->menu();
    file->addItem(fixture->item(v3d::ui::component::menu::ItemType::Action, {.label = "Open", .name = "open"}));
    file->addItem(fixture->item(v3d::ui::component::menu::ItemType::Check, {.label = "Grid", .name = "grid"}));

    const boost::shared_ptr<v3d::ui::component::menu::Menu> shading = fixture->menu();
    shading->addItem(fixture->item(v3d::ui::component::menu::ItemType::Action, {.label = "Flat", .name = "flat"}));

    const boost::shared_ptr<v3d::ui::component::menu::Item> deeper =
        fixture->item(v3d::ui::component::menu::ItemType::Submenu, {.label = "Shading", .name = ""});
    const boost::shared_ptr<v3d::ui::component::menu::Menu> view = fixture->menu();
    deeper->menu(view);
    deeper->submenu(shading);
    view->addItem(deeper);

    fixture->bar->add("File", file);
    fixture->bar->add("View", view);
}

};  // namespace v3d::ui::menubar
