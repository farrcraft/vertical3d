/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Images.h"

#include <api/ui/Component.h>
#include <api/ui/Container.h>
#include <api/ui/DrawOrder.h>
#include <api/ui/Image.h>
#include <api/ui/Interface.h>
#include <api/ui/component/Button.h>
#include <api/ui/component/Icon.h>
#include <api/ui/component/Type.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/style/Style.h>
#include <api/ui/style/Theme.h>
#include <api/ui/style/property/Image.h>

#include <string>

namespace v3d::ui {

Images::Images(const Resolve& resolve) :
    resolve_(resolve) {
}

Images::Pass Images::resolve(const Interface& ui) const {
    Pass pass;
    if (!resolve_) {
        return pass;
    }
    // the themes are resolved before the containers
    for (const boost::shared_ptr<style::Theme>& theme : ui.themes()) {
        if (theme) {
            themed(*theme, &pass);
        }
    }
    for (const boost::shared_ptr<Container>& container : ui.containers()) {
        for (const boost::shared_ptr<Component>& component : container->components()) {
            held(component, &pass);
        }
    }
    return pass;
}

Images::Pass Images::resolve(const boost::shared_ptr<Component>& component) const {
    Pass pass;
    if (resolve_) {
        held(component, &pass);
    }
    return pass;
}

void Images::held(const boost::shared_ptr<Component>& component, Pass* pass) const {
    // a container accepts a null entry, and a null component has no image to resolve
    if (!component) {
        return;
    }
    own(component, pass);
    // a toolbar's buttons and a menu's items are not children, and an icon inside a panel is
    // not in the container's list, so both are reached through what the component holds
    forEachHeld(*component, [this, pass](const boost::shared_ptr<Component>& item) { held(item, pass); });
}

void Images::themed(const style::Theme& theme, Pass* pass) const {
    for (const boost::shared_ptr<style::Style>& target : theme.getStyleSet("", "")) {
        for (const boost::shared_ptr<style::Property>& property : target->getPropertySet("", "image")) {
            const boost::shared_ptr<style::property::Image> image = boost::dynamic_pointer_cast<style::property::Image>(property);
            if (image) {
                apply(std::string(image->source()), image, pass);
            }
        }
    }
}

void Images::own(const boost::shared_ptr<Component>& component, Pass* pass) const {
    // exhaustive, so a type added to the enum fails the build here until it says whether it
    // names an image
    switch (component->type()) {
        case component::Type::Icon: {
            const boost::shared_ptr<component::Icon> icon = boost::static_pointer_cast<component::Icon>(component);
            apply(std::string(icon->source()), icon, pass);
            return;
        }
        case component::Type::Button: {
            const boost::shared_ptr<component::Button> button = boost::static_pointer_cast<component::Button>(component);
            apply(std::string(button->icon()), button, pass);
            return;
        }
        case component::Type::Menu: {
            const boost::shared_ptr<component::menu::Menu> menu = boost::static_pointer_cast<component::menu::Menu>(component);
            apply(std::string(menu->icon()), menu, pass);
            return;
        }
        case component::Type::MenuItem: {
            const boost::shared_ptr<component::menu::Item> item = boost::static_pointer_cast<component::menu::Item>(component);
            apply(std::string(item->icon()), item, pass);
            return;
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
            return;
    }
}

template <typename T>
void Images::apply(const std::string& source, const boost::shared_ptr<T>& target, Pass* pass) const {
    if (source.empty()) {
        return;
    }
    const v3d::ui::Image image = resolve_(source);
    if (!image.valid()) {
        pass->unresolved.push_back(source);
        return;
    }
    target->image(image);
    pass->resolved++;
}

};  // namespace v3d::ui
