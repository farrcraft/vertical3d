/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ComponentReader.h"

#include <api/asset/Json.h>
#include <api/event/Event.h>
#include <api/event/Router.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/ui/Component.h>
#include <api/ui/Container.h>
#include <api/ui/Layout.h>
#include <api/ui/Length.h>
#include <api/ui/component/Bar.h>
#include <api/ui/component/Box.h>
#include <api/ui/component/Button.h>
#include <api/ui/component/CheckBox.h>
#include <api/ui/component/HorizontalBox.h>
#include <api/ui/component/Icon.h>
#include <api/ui/component/Label.h>
#include <api/ui/component/Panel.h>
#include <api/ui/component/RadioButton.h>
#include <api/ui/component/Scrollbar.h>
#include <api/ui/component/SelectList.h>
#include <api/ui/component/Slider.h>
#include <api/ui/component/TabBar.h>
#include <api/ui/component/TabPage.h>
#include <api/ui/component/TextBox.h>
#include <api/ui/component/Toolbar.h>
#include <api/ui/component/Type.h>
#include <api/ui/component/VerticalBox.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/component/menu/Type.h>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <exception>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "Members.h"

#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/value.hpp>
#include <boost/make_shared.hpp>
#include <entt/entt.hpp>

namespace v3d::ui::loader {

ComponentReader::ComponentReader(const boost::shared_ptr<v3d::event::Router>& router,
    const boost::shared_ptr<entt::dispatcher>& dispatcher,
    const boost::shared_ptr<v3d::log::Logger>& logger) :
    logger_(logger),
    router_(router),
    dispatcher_(dispatcher) {
}

std::expected<void, v3d::type::Failure> ComponentReader::read(const boost::json::object& doc) {
    const std::expected<const boost::json::array*, v3d::type::Failure> containers = requiredArray(doc, "containers", "a ui document");
    if (!containers) {
        return std::unexpected(containers.error());
    }
    for (const boost::json::value& item : **containers) {
        const std::expected<const boost::json::object*, v3d::type::Failure> container = requiredObject(item, "the containers");
        if (!container) {
            return std::unexpected(container.error());
        }
        if (std::expected<void, v3d::type::Failure> read = readContainer(**container); !read) {
            return read;
        }
    }
    return {};
}

std::vector<boost::shared_ptr<Container>>& ComponentReader::containers() noexcept {
    return containers_;
}

std::expected<void, v3d::type::Failure> ComponentReader::readContainer(const boost::json::object& entry) {
    const std::expected<std::string, v3d::type::Failure> named = requiredString(entry, "name", "a container");
    if (!named) {
        return std::unexpected(named.error());
    }
    const std::string where = "the container \"" + *named + "\"";
    const std::optional<bool> visible = v3d::asset::readBool(entry, "visible");
    if (!visible) {
        return v3d::type::fail(where + " needs \"visible\" to be true or false");
    }
    const std::expected<const boost::json::array*, v3d::type::Failure> components = requiredArray(entry, "components", where);
    if (!components) {
        return std::unexpected(components.error());
    }
    // an app reaches a container by its name, so a second of one name could never be reached
    const auto alike = [&named](const boost::shared_ptr<Container>& held) {
        return held->name() == *named;
    };
    if (std::ranges::any_of(containers_, alike)) {
        return v3d::type::fail("the document holds two containers named \"" + *named + "\"");
    }
    const boost::shared_ptr<Container> container = boost::make_shared<Container>(*named, *visible);
    container->backdrop(optionalFlag(*logger_, entry, "backdrop", false));
    containers_.push_back(container);

    for (const boost::json::value& item : **components) {
        const std::expected<const boost::json::object*, v3d::type::Failure> object = requiredObject(item, "its components");
        const Read<Component> component = object ? readComponent(**object) : std::unexpected(object.error());
        if (!component) {
            return within(where, component.error());
        }
        container->add(*component);
    }
    return {};
}

ComponentReader::Read<Component> ComponentReader::buildComponent(const std::string& componentType,
    const boost::json::object& entry) {
    // the document's vocabulary is component::name()'s, so this switches on what a type is
    // rather than on what it was spelled. An exhaustive switch, so a component added to the
    // enum fails the build here until it is given a way to be built
    switch (component::parse(componentType)) {
        case component::Type::Menu: {
            Read<component::menu::Menu> menu = readMenu(entry);
            if (!menu) {
                return std::unexpected(menu.error());
            }
            // this is the menu the app navigates, so it starts as its own active level
            (*menu)->level(*menu);
            return *menu;
        }
        case component::Type::MenuBar:
            return readMenuBar(entry);
        case component::Type::Toolbar:
            return readToolbar(entry);
        case component::Type::Button:
            return readButton(entry);
        case component::Type::Label:
            return readLabel(entry);
        case component::Type::Icon:
            return readIcon(entry);
        case component::Type::Panel: {
            // a panel's colours come from its style. It reads only whether it is a recess
            boost::shared_ptr<component::Panel> panel = boost::make_shared<component::Panel>();
            panel->recess(optionalFlag(*logger_, entry, "recess", false));
            return panel;
        }
        case component::Type::Bar:
            return readBar(entry);
        case component::Type::Scrollbar:
            return readScrollbar(entry);
        case component::Type::Slider:
            return readSlider(entry);
        case component::Type::SelectList:
            return readSelectList(entry);
        case component::Type::TextBox:
            return readTextBox(entry);
        case component::Type::TabBar:
            return boost::make_shared<component::TabBar>();
        case component::Type::TabPage:
            return readTabPage(entry);
        case component::Type::CheckBox: {
            boost::shared_ptr<component::CheckBox> box = boost::make_shared<component::CheckBox>();
            readCheckBox(entry, box);
            return box;
        }
        case component::Type::RadioButton:
            return readRadioButton(entry);
        case component::Type::HorizontalBox:
        case component::Type::VerticalBox:
            return readFlowBox(componentType, entry);
        case component::Type::MenuItem:
            // built by the menu that holds it, not named as a component of its own, so parse()
            // never returns this, and a document that names it is handled as Undefined
        case component::Type::Undefined:
            break;
    }
    return v3d::type::fail("there is no ui component of the type \"" + componentType + "\"");
}

ComponentReader::Read<Component> ComponentReader::readComponent(const boost::json::object& entry) {
    const std::expected<std::string, v3d::type::Failure> typed = requiredString(entry, "type", "a component");
    if (!typed) {
        return std::unexpected(typed.error());
    }
    const std::expected<std::string, v3d::type::Failure> named = requiredString(entry, "name", "a component");
    if (!named) {
        return std::unexpected(named.error());
    }
    const std::string& componentType = *typed;
    const std::string where = "the component \"" + *named + "\"";

    const Read<Component> built = buildComponent(componentType, entry);
    if (!built) {
        return within(where, built.error());
    }
    const boost::shared_ptr<Component>& component = *built;

    component->name(*named);
    // the renderer places a menu and a docked menu bar itself, so a layout read onto one would
    // be ignored. Their other attributes are read as for any component
    const component::Type type = component::parse(componentType);
    const bool placed = type == component::Type::Menu ||
        (type == component::Type::MenuBar && boost::static_pointer_cast<component::menu::Bar>(component)->docked());
    if (!placed) {
        readLayout(entry, &component->layout());
    }
    readAttributes(entry, component);
    if (const std::expected<void, v3d::type::Failure> children = readChildren(entry, component); !children) {
        return within(where, children.error());
    }
    // the chosen tab is an index into the pages, so it is read only after the children array
    // has added them
    if (type == component::Type::TabBar) {
        if (const std::optional<int> selected = optionalInt(*logger_, entry, "selected", 0)) {
            boost::static_pointer_cast<component::TabBar>(component)->selected(*selected);
        }
    }
    return component;
}

std::expected<void, v3d::type::Failure> ComponentReader::readChildren(const boost::json::object& entry,
    const boost::shared_ptr<Component>& component) {
    const boost::json::array* children = optionalArray(*logger_, entry, "children");
    if (children == nullptr) {
        return {};
    }
    for (const boost::json::value& item : *children) {
        const std::expected<const boost::json::object*, v3d::type::Failure> object = requiredObject(item, "its children");
        const Read<Component> child = object ? readComponent(**object) : std::unexpected(object.error());
        if (!child) {
            return std::unexpected(child.error());
        }
        component->add(*child);
    }
    return {};
}

void ComponentReader::readAttributes(const boost::json::object& entry, const boost::shared_ptr<Component>& component) {
    if (const std::optional<std::string> value = optionalString(*logger_, entry, "style")) {
        component->style(*value);
    }
    component->visible(optionalFlag(*logger_, entry, "visible", component->visible()));
    component->enabled(optionalFlag(*logger_, entry, "enabled", component->enabled()));
    component->pickable(optionalFlag(*logger_, entry, "pickable", component->pickable()));
    component->focusable(optionalFlag(*logger_, entry, "focusable", component->focusable()));
    component->clip(optionalFlag(*logger_, entry, "clip", component->clip()));
    if (const std::optional<std::string> value = optionalString(*logger_, entry, "tooltip")) {
        component->tooltip(*value);
    }
    if (const std::optional<int> depth = optionalInt(*logger_, entry, "depth", 0)) {
        component->depth(static_cast<unsigned int>(*depth));
    }
}

void ComponentReader::readLayout(const boost::json::object& entry, Layout* layout) {
    readLengths(entry, "position", &layout->x, &layout->y);
    readLengths(entry, "size", &layout->width, &layout->height);
    layout->anchor = optionalChoice(*logger_, entry, "anchor", {
        { "top-left", Layout::Anchor::TopLeft },
        { "top-right", Layout::Anchor::TopRight },
        { "bottom-left", Layout::Anchor::BottomLeft },
        { "bottom-right", Layout::Anchor::BottomRight },
        { "centre", Layout::Anchor::Centre },
        { "center", Layout::Anchor::Centre } }, layout->anchor);
}

void ComponentReader::readLengths(const boost::json::object& entry, const std::string& key, Length* first,
    Length* second) {
    const boost::json::array* values = optionalArray(*logger_, entry, key);
    if (values == nullptr) {
        return;
    }
    if (values->size() != 2) {
        logger_->get()->warn("The ui member [{}] is not two lengths, so it is ignored", key);
        return;
    }
    Length* const into[] = { first, second };
    for (std::size_t index = 0; index < 2; index++) {
        const std::optional<Length> read = length((*values)[index]);
        if (read) {
            *into[index] = *read;
        } else {
            logger_->get()->warn("A length in the ui member [{}] is not pixels or a percentage, so it is ignored", key);
        }
    }
}

boost::shared_ptr<component::Button> ComponentReader::readButton(const boost::json::object& entry) {
    boost::shared_ptr<component::Button> button = boost::make_shared<component::Button>();
    if (const std::optional<std::string> value = optionalString(*logger_, entry, "label")) {
        button->label(*value);
    }
    if (const std::optional<std::string> value = optionalString(*logger_, entry, "icon")) {
        button->icon(*value);
    }
    button->toggle(optionalFlag(*logger_, entry, "toggle", false));
    button->tab(optionalChoice(*logger_, entry, "tab", {
        {"strip", component::Button::Tab::Strip}, {"choice", component::Button::Tab::Choice}}, component::Button::Tab::None));
    const v3d::event::Event command = readCommand(entry);
    if (command.context()) {
        button->event(command);
    }
    return button;
}

boost::shared_ptr<component::Bar> ComponentReader::readBar(const boost::json::object& entry) {
    boost::shared_ptr<component::Bar> bar = boost::make_shared<component::Bar>();
    if (const std::optional<float> fraction = optionalNumber(*logger_, entry, "fraction")) {
        bar->fraction(*fraction);
    }
    bar->direction(optionalChoice(*logger_, entry, "direction", {
        { "horizontal", component::Bar::Direction::Horizontal },
        { "vertical", component::Bar::Direction::Vertical } }, bar->direction()));
    return bar;
}

boost::shared_ptr<component::Slider> ComponentReader::readSlider(const boost::json::object& entry) {
    boost::shared_ptr<component::Slider> slider = boost::make_shared<component::Slider>();
    slider->range({.minimum = optionalNumber(*logger_, entry, "minimum").value_or(0.0F),
        .maximum = optionalNumber(*logger_, entry, "maximum").value_or(1.0F),
        .step = optionalNumber(*logger_, entry, "step").value_or(0.0F)});
    slider->value(optionalNumber(*logger_, entry, "value").value_or(slider->minimum()));
    const v3d::event::Event command = readCommand(entry);
    if (command.context()) {
        slider->event(command);
    }
    return slider;
}

boost::shared_ptr<component::Scrollbar> ComponentReader::readScrollbar(const boost::json::object& entry) {
    boost::shared_ptr<component::Scrollbar> bar = boost::make_shared<component::Scrollbar>();
    bar->direction(optionalChoice(*logger_, entry, "direction", {
        { "vertical", component::Scrollbar::Direction::Vertical },
        { "horizontal", component::Scrollbar::Direction::Horizontal } }, bar->direction()));
    // whatever fills the scrolled component sets the real range, so a range in the document
    // is only a starting one
    const std::optional<float> content = optionalNumber(*logger_, entry, "content");
    const std::optional<float> page = optionalNumber(*logger_, entry, "page");
    if (content && page) {
        bar->range(*content, *page);
    }
    if (const std::optional<float> offset = optionalNumber(*logger_, entry, "offset")) {
        bar->offset(*offset);
    }
    return bar;
}

ComponentReader::Read<component::SelectList> ComponentReader::readSelectList(const boost::json::object& entry) {
    boost::shared_ptr<component::SelectList> list = boost::make_shared<component::SelectList>();
    // the app usually fills a list's rows, so a document may name none
    if (const boost::json::array* items = optionalArray(*logger_, entry, "items")) {
        std::vector<std::string> rows;
        for (const boost::json::value& item : *items) {
            if (!item.is_string()) {
                return v3d::type::fail("a list has an item that is not a string");
            }
            rows.emplace_back(item.as_string().c_str());
        }
        list->items(rows);
    }
    if (const std::optional<int> selected = optionalInt(*logger_, entry, "selected", -1)) {
        list->selected(*selected);
    }
    const v3d::event::Event command = readCommand(entry);
    if (command.context()) {
        list->event(command);
    }
    return list;
}

boost::shared_ptr<component::TextBox> ComponentReader::readTextBox(const boost::json::object& entry) {
    boost::shared_ptr<component::TextBox> box = boost::make_shared<component::TextBox>();
    if (const std::optional<std::string> value = optionalString(*logger_, entry, "text")) {
        box->text(*value);
    }
    if (const std::optional<std::string> value = optionalString(*logger_, entry, "placeholder")) {
        box->placeholder(*value);
    }
    if (const std::optional<int> limit = optionalInt(*logger_, entry, "limit", 0)) {
        box->limit(static_cast<std::size_t>(*limit));
    }
    const v3d::event::Event command = readCommand(entry);
    if (command.context()) {
        box->event(command);
    }
    return box;
}

boost::shared_ptr<component::TabPage> ComponentReader::readTabPage(const boost::json::object& entry) {
    boost::shared_ptr<component::TabPage> page = boost::make_shared<component::TabPage>();
    if (const std::optional<std::string> value = optionalString(*logger_, entry, "label")) {
        page->label(*value);
    }
    return page;
}

boost::shared_ptr<component::RadioButton> ComponentReader::readRadioButton(const boost::json::object& entry) {
    boost::shared_ptr<component::RadioButton> radio = boost::make_shared<component::RadioButton>();
    readCheckBox(entry, radio);
    if (const std::optional<std::string> value = optionalString(*logger_, entry, "group")) {
        radio->group(*value);
    }
    return radio;
}

boost::shared_ptr<component::Box> ComponentReader::readFlowBox(const std::string& componentType,
    const boost::json::object& entry) {
    boost::shared_ptr<component::Box> box = component::parse(componentType) == component::Type::VerticalBox
        ? boost::static_pointer_cast<component::Box>(boost::make_shared<component::VerticalBox>())
        : boost::static_pointer_cast<component::Box>(boost::make_shared<component::HorizontalBox>());
    readBox(entry, box);
    return box;
}

void ComponentReader::readCheckBox(const boost::json::object& entry, const boost::shared_ptr<component::CheckBox>& box) {
    if (const std::optional<std::string> value = optionalString(*logger_, entry, "label")) {
        box->label(*value);
    }
    // "checked" in the document is the state the ui starts in. After that, whatever handles
    // the command sets it
    box->checked(optionalFlag(*logger_, entry, "checked", false));
    const v3d::event::Event command = readCommand(entry);
    if (command.context()) {
        box->event(command);
    }
}

void ComponentReader::readBox(const boost::json::object& entry, const boost::shared_ptr<component::Box>& box) {
    if (const std::optional<float> spacing = optionalNumber(*logger_, entry, "spacing")) {
        box->spacing(*spacing);
    }
    box->stretch(optionalFlag(*logger_, entry, "stretch", box->stretch()));
    box->wrap(optionalFlag(*logger_, entry, "wrap", box->wrap()));
}

boost::shared_ptr<component::Label> ComponentReader::readLabel(const boost::json::object& entry) {
    boost::shared_ptr<component::Label> label = boost::make_shared<component::Label>();
    if (const std::optional<std::string> value = optionalString(*logger_, entry, "label")) {
        label->text(*value);
    }
    return label;
}

boost::shared_ptr<component::Icon> ComponentReader::readIcon(const boost::json::object& entry) {
    // an icon with no source shows nothing until the app gives it an image
    return boost::make_shared<component::Icon>(optionalString(*logger_, entry, "source").value_or(std::string()));
}

ComponentReader::Read<component::menu::Bar> ComponentReader::readMenuBar(const boost::json::object& entry) {
    boost::shared_ptr<component::menu::Bar> bar = boost::make_shared<component::menu::Bar>();
    bar->docked(optionalFlag(*logger_, entry, "docked", true));
    bar->opacity(optionalNumber(*logger_, entry, "opacity").value_or(1.0F));
    if (const std::optional<std::string> note = optionalString(*logger_, entry, "note")) {
        bar->note(*note);
    }

    const std::expected<const boost::json::array*, v3d::type::Failure> menus = requiredArray(entry, "menus", "a menu bar");
    if (!menus) {
        return std::unexpected(menus.error());
    }
    for (const boost::json::value& item : **menus) {
        const std::expected<const boost::json::object*, v3d::type::Failure> menuEntry = requiredObject(item, "its menus");
        if (!menuEntry) {
            return std::unexpected(menuEntry.error());
        }
        const std::expected<std::string, v3d::type::Failure> label = requiredString(**menuEntry, "label", "a menu");
        if (!label) {
            return std::unexpected(label.error());
        }
        const Read<component::menu::Menu> read = readMenu(**menuEntry);
        if (!read) {
            return within("the menu \"" + *label + "\"", read.error());
        }
        const boost::shared_ptr<component::menu::Menu>& menu = *read;
        menu->name(*label);
        // a bar's menus are dropped rather than navigated, so none of them is a level and none
        // starts with an item active
        menu->active(-1);
        if (const std::optional<std::string> icon = optionalString(*logger_, **menuEntry, "icon")) {
            menu->icon(*icon);
        }
        menu->drop(optionalFlag(*logger_, **menuEntry, "drop", false));
        menu->emphasis(optionalFlag(*logger_, **menuEntry, "emphasis", false));
        menu->accent(optionalFlag(*logger_, **menuEntry, "accent", false));
        menu->named(optionalFlag(*logger_, **menuEntry, "named", false));
        bar->add(*label, menu);
    }
    return bar;
}

ComponentReader::Read<component::menu::Menu> ComponentReader::readMenu(const boost::json::object& entry) {
    boost::shared_ptr<component::menu::Menu> menu = boost::make_shared<component::menu::Menu>(dispatcher_);

    const std::expected<const boost::json::array*, v3d::type::Failure> items = requiredArray(entry, "items", "a menu");
    if (!items) {
        return std::unexpected(items.error());
    }
    for (const boost::json::value& item : **items) {
        const std::expected<const boost::json::object*, v3d::type::Failure> itemEntry = requiredObject(item, "its items");
        if (!itemEntry) {
            return std::unexpected(itemEntry.error());
        }
        const std::expected<std::string, v3d::type::Failure> typeName = requiredString(**itemEntry, "type", "a menu item");
        if (!typeName) {
            return std::unexpected(typeName.error());
        }
        const component::menu::ItemType itemType = component::menu::stringToType(*typeName);
        if (itemType == component::menu::ItemType::Unknown) {
            return v3d::type::fail("there is no menu item of the type \"" + *typeName + "\"");
        }
        // a separator shows no text, so it is the one item that needs no label
        const std::expected<std::string, v3d::type::Failure> label = itemType == component::menu::ItemType::Separator
            ? std::expected<std::string, v3d::type::Failure>(optionalString(*logger_, **itemEntry, "label").value_or(std::string()))
            : requiredString(**itemEntry, "label", "a menu item");
        if (!label) {
            return std::unexpected(label.error());
        }

        const v3d::event::Event command = readCommand(**itemEntry);

        const boost::shared_ptr<component::menu::Item> menuItem = boost::make_shared<component::menu::Item>(itemType, *label);
        // the owning menu has to be set before the submenu below, which reads it to find its parent
        menuItem->menu(menu);
        if (command.context()) {
            menuItem->event(command);
        }
        if (const std::optional<std::string> icon = optionalString(*logger_, **itemEntry, "icon")) {
            menuItem->icon(*icon);
        }
        readSetting(**itemEntry, menuItem.get());

        menu->addItem(menuItem);

        if (itemType == component::menu::ItemType::Submenu) {
            // a submenu that fails to read fails the whole menu
            const Read<component::menu::Menu> submenu = readMenu(**itemEntry);
            if (!submenu) {
                return within("the submenu \"" + *label + "\"", submenu.error());
            }
            // a submenu is titled by the item that opens it, unless it names a title of its own
            if ((*submenu)->title().empty()) {
                (*submenu)->title(*label);
            }
            menuItem->submenu(*submenu);
        }
    }
    if (const std::optional<std::string> title = optionalString(*logger_, entry, "title")) {
        menu->title(*title);
    }
    menu->active(0);
    return menu;
}

void ComponentReader::readSetting(const boost::json::object& entry, component::menu::Item* item) {
    if (item->itemType() == component::menu::ItemType::Slider) {
        constexpr int lowest = std::numeric_limits<int>::min();
        component::menu::Item::Range span;
        span.minimum = optionalInt(*logger_, entry, "minimum", lowest).value_or(span.minimum);
        span.maximum = optionalInt(*logger_, entry, "maximum", lowest).value_or(span.maximum);
        span.step = optionalInt(*logger_, entry, "step", 1).value_or(span.step);
        item->range(span);
        if (const std::optional<int> value = optionalInt(*logger_, entry, "value", lowest)) {
            item->value(*value);
            // clamped to the range it was given
            item->range(span);
        }
    }
    // the command is written whole, as a binding document writes it: its context, "::" and its name
    if (const std::optional<std::string> binds = optionalString(*logger_, entry, "binds")) {
        const std::size_t split = binds->find("::");
        if (split == std::string::npos || split == 0 || split + 2 >= binds->size()) {
            logger_->get()->warn("A menu item binds [{}], which is not a context and a command", *binds);
        } else {
            item->binds(v3d::event::Event(binds->substr(split + 2), router_->resolveContext(binds->substr(0, split))));
        }
    }
}

v3d::event::Event ComponentReader::readCommand(const boost::json::object& entry) {
    const std::string command = optionalString(*logger_, entry, "command").value_or(std::string());
    const std::string context = optionalString(*logger_, entry, "context").value_or(std::string());
    if (context.empty() || command.empty()) {
        return v3d::event::Event();
    }
    v3d::event::Event event(command, router_->resolveContext(context));
    // what the event carries for its handler, such as which of several alike components sent it
    if (const boost::json::value* data = entry.if_contains("data")) {
        if (data->is_int64()) {
            event.data(static_cast<int>(data->as_int64()));
        } else if (data->is_bool()) {
            event.data(data->as_bool());
        } else if (data->is_string()) {
            event.data(std::string(data->as_string()));
        } else {
            logger_->get()->warn("A command's data is a whole number, a flag or a string, so it is ignored");
        }
    }
    return event;
}

ComponentReader::Read<component::Toolbar> ComponentReader::readToolbar(const boost::json::object& entry) {
    const component::Toolbar::Edge edge = optionalChoice(*logger_, entry, "edge", {
        { "top", component::Toolbar::Edge::Top },
        { "left", component::Toolbar::Edge::Left } }, component::Toolbar::Edge::Top);
    boost::shared_ptr<component::Toolbar> bar = boost::make_shared<component::Toolbar>(edge);

    const std::expected<const boost::json::array*, v3d::type::Failure> buttons = requiredArray(entry, "buttons", "a toolbar");
    if (!buttons) {
        return std::unexpected(buttons.error());
    }
    for (const boost::json::value& item : **buttons) {
        const std::expected<const boost::json::object*, v3d::type::Failure> buttonEntry = requiredObject(item, "its buttons");
        if (!buttonEntry) {
            return std::unexpected(buttonEntry.error());
        }
        // a separator is a rule before the next button, as it is between a menu's items
        if (optionalString(*logger_, **buttonEntry, "type") == std::optional<std::string>("separator")) {
            bar->separate();
            continue;
        }
        // a toolbar button is read the same way as a button in a container, so "enabled",
        // "style", "name" and "visible" on one mean what they mean anywhere else
        const boost::shared_ptr<component::Button> button = readButton(**buttonEntry);
        readAttributes(**buttonEntry, button);
        if (const std::optional<std::string> name = optionalString(*logger_, **buttonEntry, "name")) {
            button->name(*name);
        }
        bar->add(button);
    }
    return bar;
}

std::optional<Length> ComponentReader::length(const boost::json::value& value) {
    if (value.is_number()) {
        return Length(static_cast<float>(value.to_number<double>()), Length::Unit::Pixels);
    }
    if (!value.is_string()) {
        return std::nullopt;
    }
    const std::string text(value.as_string().c_str());
    if (text.size() < 2 || text.back() != '%') {
        return std::nullopt;
    }
    try {
        std::size_t read = 0;
        const float fraction = std::stof(text.substr(0, text.size() - 1), &read);
        if (read != text.size() - 1) {
            return std::nullopt;
        }
        return Length(fraction, Length::Unit::Percent);
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

};  // namespace v3d::ui::loader
