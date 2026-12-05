/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "CameraMenu.h"

#include <api/event/Event.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/component/menu/Type.h>
#include <vertical3d/src/control/chrome/Area.h>

#include <cstdint>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::chrome {

/**
 **/
CameraMenu::CameraMenu(const boost::shared_ptr<v3d::ui::component::menu::Bar>& bar) :
    bar_(bar) {
}

/**
 **/
void CameraMenu::sync(const Area::Cameras& cameras, std::int64_t looking) {
    const boost::shared_ptr<v3d::ui::component::menu::Item> front = bar_ ? bar_->find("view::camera::front") : nullptr;
    const boost::shared_ptr<v3d::ui::component::menu::Menu> owner = front ? front->menu().lock() : nullptr;
    if (!owner) {
        return;
    }
    if (listed_ != cameras) {
        if (!items_) {
            items_ = owner->count();
        }
        owner->removeFrom(*items_);
        if (!cameras.empty()) {
            owner->addItem(boost::make_shared<v3d::ui::component::menu::Item>(v3d::ui::component::menu::ItemType::Separator, std::string()));
        }
        for (const Area::SceneCamera& camera : cameras) {
            const boost::shared_ptr<v3d::ui::component::menu::Item> item =
                boost::make_shared<v3d::ui::component::menu::Item>(v3d::ui::component::menu::ItemType::Radio, camera.name);
            item->menu(owner);
            v3d::event::Event event("camera::scene", front->event().context());
            event.data(std::to_string(camera.id));
            item->event(event);
            owner->addItem(item);
        }
        listed_ = cameras;
    }
    Area::checkCamera(owner.get(), looking);
}

};  // namespace v3d::editor::control::chrome
