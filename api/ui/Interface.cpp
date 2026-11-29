/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#include "Interface.h"

#include <api/event/Router.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/ui/DrawOrder.h>
#include <api/ui/Image.h>
#include <api/ui/component/Button.h>
#include <api/ui/component/Icon.h>
#include <api/ui/component/Type.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/style/Style.h>
#include <api/ui/style/Theme.h>
#include <api/ui/style/property/Image.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Component.h"
#include "Container.h"
#include "Loader.h"

#include <boost/make_shared.hpp>

namespace v3d::ui {

Interface::Interface(const boost::shared_ptr<v3d::event::Router>& router, const boost::shared_ptr<entt::dispatcher>& dispatcher,
    const boost::shared_ptr<v3d::log::Logger>& logger) :
    logger_(logger), router_(router), dispatcher_(dispatcher) {
}

const boost::shared_ptr<entt::dispatcher>& Interface::dispatcher() const noexcept {
    return dispatcher_;
}

std::expected<void, v3d::type::Failure> Interface::load(const boost::json::object& config) {
    Loader loader(router_, dispatcher_, logger_);
    if (std::expected<void, v3d::type::Failure> read = loader.load(config); !read) {
        return read;
    }
    containers_ = std::move(loader.containers());
    themes_ = std::move(loader.themes());

    // the first theme loaded is active unless the document names one, so a config with a
    // single theme needs no field for it
    activeTheme_ = themes_.empty() ? nullptr : themes_.front();
    // the loader refuses a document whose active theme it does not hold
    if (!loader.active().empty()) {
        return activeTheme(loader.active());
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Interface::add(const boost::json::object& document, std::string_view before) {
    Loader loader(router_, dispatcher_, logger_);
    if (std::expected<void, v3d::type::Failure> loaded = loader.loadContainers(document); !loaded) {
        return loaded;
    }
    std::vector<boost::shared_ptr<Container>>& read = loader.containers();
    for (const boost::shared_ptr<Container>& made : read) {
        if (container(made->name())) {
            return v3d::type::fail("the ui already holds a container named \"" + std::string(made->name()) + "\"");
        }
    }
    const auto at = std::ranges::find_if(containers_,
        [before](const boost::shared_ptr<Container>& held) { return !before.empty() && held && held->name() == before; });
    containers_.insert(at, read.begin(), read.end());
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Interface::beneath(const boost::json::object& document) {
    Loader loader(router_, dispatcher_, logger_);
    if (std::expected<void, v3d::type::Failure> loaded = loader.loadThemes(document); !loaded) {
        return loaded;
    }
    std::vector<boost::shared_ptr<style::Theme>>& read = loader.themes();
    if (themes_.empty()) {
        themes_ = std::move(read);
        activeTheme_ = themes_.empty() ? nullptr : themes_.front();
        return {};
    }
    for (const boost::shared_ptr<style::Theme>& theme : themes_) {
        for (const boost::shared_ptr<style::Theme>& lower : read) {
            theme->beneath(*lower);
        }
    }
    return {};
}

/**
 **/
bool Interface::remove(std::string_view name) {
    const auto found = std::ranges::find_if(containers_,
        [name](const boost::shared_ptr<Container>& held) { return held && held->name() == name; });
    if (found == containers_.end()) {
        return false;
    }
    const boost::shared_ptr<Container> gone = std::move(*found);
    containers_.erase(found);
    // something else may still hold the component, so its weak handle would not expire
    if (holds(*gone, focused())) {
        focus(boost::shared_ptr<Component>());
    }
    if (holds(*gone, hovered())) {
        hovered(boost::shared_ptr<Component>());
    }
    return true;
}

/**
 **/
std::size_t Interface::resolveThemeImages(const Resolve& resolve) {
    std::size_t resolved = 0;
    for (const boost::shared_ptr<style::Theme>& theme : themes_) {
        for (const boost::shared_ptr<style::Style>& target : theme->getStyleSet("", "")) {
            for (const boost::shared_ptr<style::Property>& property : target->getPropertySet("", "image")) {
                const boost::shared_ptr<style::property::Image> image =
                    boost::dynamic_pointer_cast<style::property::Image>(property);
                if (!image) {
                    continue;
                }
                const v3d::ui::Image resolvedImage = resolve(std::string(image->source()));
                if (!resolvedImage.valid()) {
                    logger_->get()->error("Unable to resolve the ui image [{}]", image->source());
                    continue;
                }
                image->image(resolvedImage);
                resolved++;
            }
        }
    }
    return resolved;
}

std::size_t Interface::resolveComponentImages(const Resolve& resolve, const boost::shared_ptr<Component>& component) {
    // a container accepts a null entry, and a null component has no image to resolve
    if (!component) {
        return 0;
    }
    std::size_t resolved = resolveOwnImage(resolve, component) ? 1 : 0;
    // a toolbar's buttons and a menu's items are not children, and an icon inside a panel is
    // not in the container's list, so both are reached through what the component holds
    forEachHeld(*component, [this, &resolve, &resolved](const boost::shared_ptr<Component>& item) {
        resolved += resolveComponentImages(resolve, item);
    });
    return resolved;
}

bool Interface::resolveOwnImage(const Resolve& resolve, const boost::shared_ptr<Component>& component) {
    // exhaustive, so a type added to the enum fails the build here until it says whether it
    // names an image
    switch (component->type()) {
        case component::Type::Icon: {
            const boost::shared_ptr<component::Icon> icon = boost::static_pointer_cast<component::Icon>(component);
            return resolveIcon(resolve, std::string(icon->source()), icon);
        }
        case component::Type::Button: {
            const boost::shared_ptr<component::Button> button = boost::static_pointer_cast<component::Button>(component);
            return resolveIcon(resolve, std::string(button->icon()), button);
        }
        case component::Type::Menu: {
            const boost::shared_ptr<component::menu::Menu> menu = boost::static_pointer_cast<component::menu::Menu>(component);
            return resolveIcon(resolve, std::string(menu->icon()), menu);
        }
        case component::Type::MenuItem: {
            const boost::shared_ptr<component::menu::Item> item = boost::static_pointer_cast<component::menu::Item>(component);
            return resolveIcon(resolve, std::string(item->icon()), item);
        }
        case component::Type::Undefined:
        case component::Type::Bar:
        case component::Type::CheckBox:
        case component::Type::HorizontalBox:
        case component::Type::Label:
        case component::Type::MenuBar:
        case component::Type::Panel:
        case component::Type::RadioButton:
        case component::Type::Scrollbar:
        case component::Type::SelectList:
        case component::Type::Slider:
        case component::Type::TabBar:
        case component::Type::TabPage:
        case component::Type::TextBox:
        case component::Type::Toolbar:
        case component::Type::VerticalBox:
            // these name no image of their own
            return false;
    }
    return false;
}

std::size_t Interface::resolveContainerImages(const Resolve& resolve) {
    std::size_t resolved = 0;
    for (const boost::shared_ptr<Container>& container : containers_) {
        for (const boost::shared_ptr<Component>& component : container->components()) {
            resolved += resolveComponentImages(resolve, component);
        }
    }
    return resolved;
}

std::size_t Interface::resolveImages(const Resolve& resolve) {
    if (!resolve) {
        return 0;
    }
    // two statements, because the order a sum evaluates its operands in is unspecified, and the
    // themes are resolved before the containers
    const std::size_t themes = resolveThemeImages(resolve);
    return themes + resolveContainerImages(resolve);
}

/**
 **/
template <typename T>
bool Interface::resolveIcon(const Resolve& resolve, const std::string& source, const boost::shared_ptr<T>& target) {
    // a component naming no image is not a failure - most of them name none
    if (source.empty()) {
        return false;
    }
    const v3d::ui::Image image = resolve(source);
    if (!image.valid()) {
        logger_->get()->error("Unable to resolve the ui image [{}]", source);
        return false;
    }
    target->image(image);
    return true;
}

/**
 **/
boost::shared_ptr<style::Theme> Interface::theme(const std::string_view& name) const {
    auto it = themes_.begin();
    for (; it != themes_.end(); ++it) {
        if ((*it)->name() == name) {
            return *it;
        }
    }
    return nullptr;
}

/**
 **/
void Interface::focus(const boost::shared_ptr<Component>& component) {
    // a component that is not focusable, or not usable, is treated as null
    const boost::shared_ptr<Component> wanted =
        component && component->focusable() && usable(*component) ? component : boost::shared_ptr<Component>();
    const boost::shared_ptr<Component> was = focused_.lock();
    if (was == wanted) {
        return;
    }
    if (was) {
        was->focused(false);
    }
    if (wanted) {
        wanted->focused(true);
    }
    focused_ = wanted;
    // called after both components' flags are set, so a listener that calls focused() sees
    // the finished move
    moved_.publish(wanted);
}

/**
 **/
entt::sink<Interface::Focused> Interface::onFocus() {
    return entt::sink<Focused>(moved_);
}

/**
 **/
void Interface::hovered(const boost::shared_ptr<Component>& component) {
    hovered_ = component;
}

boost::shared_ptr<Component> Interface::hovered() const {
    return hovered_.lock();
}

boost::shared_ptr<Component> Interface::focused() const {
    return focused_.lock();
}

/**
 **/
bool Interface::reachable(const boost::shared_ptr<Component>& component) const {
    if (!component) {
        return false;
    }
    const std::vector<boost::shared_ptr<Component>> order = tabOrder();
    return std::find(order.begin(), order.end(), component) != order.end();
}

bool Interface::within(const boost::shared_ptr<Component>& root, const boost::shared_ptr<Component>& component) {
    if (root == component) {
        return true;
    }
    // a toolbar's button is held outside children(), and is still the container's to drop
    bool found = false;
    forEachHeld(*root, [&found, &component](const boost::shared_ptr<Component>& item) {
        found = found || within(item, component);
    });
    return found;
}

/**
 **/
bool Interface::holds(const Container& container, const boost::shared_ptr<Component>& component) {
    return component && std::ranges::any_of(container.components(),
        [&component](const boost::shared_ptr<Component>& root) { return root && within(root, component); });
}

void Interface::focusable(const boost::shared_ptr<Component>& component,
    std::vector<boost::shared_ptr<Component>>* found) {
    if (!component || !accepts(*component)) {
        return;  // a hidden or disabled subtree is skipped whole, not just its root
    }
    if (component->focusable()) {
        found->push_back(component);
    }
    forEachDrawn(*component, [found](const boost::shared_ptr<Component>& child) { focusable(child, found); });
}

/**
 **/
std::vector<boost::shared_ptr<Component>> Interface::tabOrder() const {
    std::vector<boost::shared_ptr<Component>> order;
    for (const boost::shared_ptr<Container>& holder : containers_) {
        if (!holder || !holder->visible()) {
            continue;
        }
        for (const boost::shared_ptr<Component>& component : holder->ordered()) {
            focusable(component, &order);
        }
    }
    return order;
}

/**
 **/
bool Interface::focusFirst() {
    const std::vector<boost::shared_ptr<Component>> order = tabOrder();
    if (order.empty()) {
        return false;
    }
    focus(order.front());
    return true;
}

/**
 **/
bool Interface::focusNext(bool forward) {
    const boost::shared_ptr<Component> was = focused_.lock();
    if (!was) {
        return false;
    }

    const std::vector<boost::shared_ptr<Component>> order = tabOrder();
    if (order.empty()) {
        return false;
    }
    const auto here = std::find(order.begin(), order.end(), was);
    if (here == order.end()) {
        // the focused component is not reachable: it was hidden, disabled or taken out of the
        // tree. There is no place in the order to move on from, so the order starts again at
        // one end
        focus(forward ? order.front() : order.back());
        return true;
    }
    if (order.size() < 2) {
        return false;
    }
    const std::size_t at = static_cast<std::size_t>(here - order.begin());
    const std::size_t next = forward ? (at + 1) % order.size()
        : (at + order.size() - 1) % order.size();
    focus(order[next]);
    return true;
}

/**
 **/
boost::shared_ptr<style::Theme> Interface::activeTheme() const {
    return activeTheme_;
}

/**
 **/
void Interface::shareThemes(const Interface& other) {
    themes_ = other.themes_;
    activeTheme_ = other.activeTheme_;
}

/**
 **/
std::expected<void, v3d::type::Failure> Interface::activeTheme(const std::string_view& name) {
    const boost::shared_ptr<style::Theme> found = theme(name);
    if (!found) {
        return v3d::type::fail("the ui holds no theme named \"" + std::string(name) + "\"");
    }
    activeTheme_ = found;
    return {};
}

boost::shared_ptr<Container> Interface::container(const std::string_view& name) {
    auto containers = containers_.begin();
    for (; containers != containers_.end(); ++containers) {
        if ((*containers)->name() == name) {
            return *containers;
        }
    }
    return nullptr;
}
/**
 **/
const std::vector<boost::shared_ptr<Container>>& Interface::containers() const noexcept {
    return containers_;
}

};  // namespace v3d::ui
