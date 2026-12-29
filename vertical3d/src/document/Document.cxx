/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"
#include "Counted.h"
#include "HeldImages.h"

#include "Outcome.h"

#include <api/animation/Curve.h>
#include <api/brep/Primitives.h>
#include <api/colour/Config.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/usd/Usd.h>
#include <api/log/Logger.h>
#include <api/material/Composition.h>
#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/textures/Compose.h>
#include <api/material/textures/Find.h>
#include <api/material/textures/Found.h>
#include <api/material/textures/Preset.h>
#include <api/material/textures/Presets.h>
#include <api/material/textures/Set.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/material/Library.h>
#include <vertical3d/src/command/Attribute.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Create.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/command/Edit.h>
#include <vertical3d/src/command/Group.h>
#include <vertical3d/src/command/Import.h>
#include <vertical3d/src/command/Key.h>
#include <vertical3d/src/command/Keyed.h>
#include <vertical3d/src/command/Keys.h>
#include <vertical3d/src/command/Look.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/command/Modelling.h>
#include <vertical3d/src/command/Parent.h>
#include <vertical3d/src/command/Pattern.h>
#include <vertical3d/src/command/Place.h>
#include <vertical3d/src/command/Reorder.h>
#include <vertical3d/src/command/Settings.h>
#include <vertical3d/src/command/Show.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/command/TextureSet.h>
#include <vertical3d/src/command/Timeline.h>
#include <vertical3d/src/command/Unique.h>
#include <vertical3d/src/command/Units.h>
#include <vertical3d/src/command/Uvs.h>
#include <vertical3d/src/command/Vertex.h>
#include <vertical3d/src/manipulator/FigurePart.h>
#include <vertical3d/src/manipulator/Target.h>
#include <vertical3d/src/render/RIBExportVisitor.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/CurveKey.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/exchange/Baking.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/FrameKey.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/store/Project.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <expected>
#include <format>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/system/error_code.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::document {

const char* const Document::TEXTURES = "assets/textures";
const char* const Document::TEXTURE_PRESETS = "presets/textures";

Document::Document(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::filesystem::path& project) :
    logger_(logger),
    scene_(boost::make_shared<scene::Scene>()),
    history_(boost::make_shared<command::Stack>()),
    project_(boost::make_shared<store::Project>(logger, project)),
    sinceAutosave_(0) {
}

const boost::shared_ptr<scene::Scene>& Document::scene() const noexcept {
    return scene_;
}

const boost::shared_ptr<command::Stack>& Document::history() const noexcept {
    return history_;
}

const boost::shared_ptr<store::Project>& Document::project() const noexcept {
    return project_;
}

bool Document::dirty() const noexcept {
    return history_->dirty();
}

Outcome Document::create(const boost::shared_ptr<scene::item::Item>& item, const std::string& name) {
    if (item->name().empty()) {
        item->name(titled(name));
    }
    // the command does the creating, so making an item and redoing one run the same code
    return commit(boost::make_shared<command::Create>(scene_, item, name), [this, &name]() { return "created a " + name + " - " + items(scene_->count()); });
}

Outcome Document::createPrimitive(Primitive primitive) {
    switch (primitive) {
        case Primitive::Cube:
            return create(boost::make_shared<scene::item::Mesh>(v3d::brep::cube()), "cube");
        case Primitive::Plane:
            return create(boost::make_shared<scene::item::Mesh>(v3d::brep::plane()), "plane");
        case Primitive::Cylinder:
            return create(boost::make_shared<scene::item::Mesh>(v3d::brep::cylinder()), "cylinder");
        case Primitive::Cone:
            return create(boost::make_shared<scene::item::Mesh>(v3d::brep::cone()), "cone");
    }
    return {};
}

Outcome Document::createCamera(const v3d::type::camera::Profile& at, scene::item::Camera::Projection projection) {
    const char* name = projection == scene::item::Camera::Projection::Orthographic ? "orthographic camera" : "perspective camera";
    return create(create_camera(at, projection), name);
}

Outcome Document::createLight(const v3d::type::camera::Profile& at, scene::item::Light::Type type) {
    const char* name = "point light";
    if (type == scene::item::Light::Type::Distant) {
        name = "distant light";
    } else if (type == scene::item::Light::Type::Spot) {
        name = "spot light";
    }
    return create(create_light(at, type), name);
}

Outcome Document::createCurve(scene::item::CurveType type) {
    const char* name = "poly curve";
    if (type == scene::item::CurveType::Bezier) {
        name = "Bezier curve";
    } else if (type == scene::item::CurveType::CatmullRom) {
        name = "Catmull-Rom curve";
    } else if (type == scene::item::CurveType::Nurbs) {
        name = "NURBS curve";
    }
    return create(create_curve(type), name);
}

Outcome Document::group(const scene::Items& items) {
    for (const boost::shared_ptr<scene::item::Item>& item : scene_->uppermost(items)) {
        if (const scene::CutOff cut = scene::cutOff(*scene_, item, nullptr); !cut.empty()) {
            return v3d::type::fail("group: " + bearing(*item, cut));
        }
    }
    const boost::shared_ptr<command::Group> command = boost::make_shared<command::Group>(scene_, items);
    if (command->empty()) {
        return v3d::type::fail("a group gathers items, and none was given");
    }
    return commit(command, [this, &items]() { return "grouped " + Document::items(items.size()) + " - " + Document::items(scene_->count()); });
}

Outcome Document::hide(const scene::Items& items) {
    return inViews(items, false, { .name = "hide", .done = "hid " + Document::items(items.size()) }, "nothing given is shown");
}

Outcome Document::show(const scene::Items& items) {
    return inViews(items, true, { .name = "show", .done = "showed " + Document::items(items.size()) }, "nothing given is hidden");
}

Outcome Document::showAll() {
    return inViews(scene_->items(), true, { .name = "show all", .done = "showed every item" }, "nothing is hidden");
}

Outcome Document::inViews(const scene::Items& items, bool shown, const Said& said, const std::string& unchanged) {
    std::vector<command::Show::Change> changes;
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        changes.push_back({ .item = item, .shown = { .views = shown, .renders = item->shown().renders } });
    }
    const boost::shared_ptr<command::Show> command = boost::make_shared<command::Show>(scene_, changes, said.name);
    if (command->empty()) {
        return v3d::type::fail(said.name + ": " + unchanged);
    }
    return commit(command, said.done);
}

Outcome Document::isolate(const scene::Items& items) {
    if (items.empty()) {
        return v3d::type::fail("isolate: an isolation keeps items shown, and none was given");
    }
    // the items and what is above them are shown, what is beneath them is left alone, and the
    // rest is hidden
    std::set<unsigned int> shown;
    std::set<unsigned int> beneath;
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        shown.insert(item->id());
        for (const boost::shared_ptr<scene::item::Item>& above : scene_->ancestors(item->id())) {
            shown.insert(above->id());
        }
    }
    for (const boost::shared_ptr<scene::item::Item>& item : scene_->items()) {
        const scene::Items above = scene_->ancestors(item->id());
        const auto given = [&items](const boost::shared_ptr<scene::item::Item>& each) { return std::ranges::find(items, each) != items.end(); };
        if (std::ranges::any_of(above, given)) {
            beneath.insert(item->id());
        }
    }
    std::vector<command::Show::Change> changes;
    for (const boost::shared_ptr<scene::item::Item>& item : scene_->items()) {
        if (!beneath.contains(item->id()) || shown.contains(item->id())) {
            changes.push_back({ .item = item, .shown = { .views = shown.contains(item->id()), .renders = item->shown().renders } });
        }
    }
    const boost::shared_ptr<command::Show> command = boost::make_shared<command::Show>(scene_, changes, "isolate");
    if (command->empty()) {
        return v3d::type::fail("isolate: only those items are shown already");
    }
    return commit(command, "isolated " + Document::items(items.size()));
}

Outcome Document::importScene(const boost::filesystem::path& file) {
    const std::string name = file.filename().string();
    std::string extension = file.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    // the renders' own libraries, which a file's materials are translated against
    const boost::filesystem::path materialx = v3d::moya::runtimeDirectory() / v3d::moya::material::Library::kDirectory;
    v3d::interchange::Read read;
    if (extension == ".gltf" || extension == ".glb") {
        read = v3d::interchange::gltf::read(file.string(), materialx);
    } else if (extension == ".usd" || extension == ".usda" || extension == ".usdc" || extension == ".usdz") {
        read = v3d::interchange::usd::read(file.string(), materialx);
    } else {
        return v3d::type::fail("import: " + name + " is neither glTF nor USD");
    }
    if (!read) {
        return v3d::type::fail("import: " + read.error().describe());
    }
    scene::exchange::Import imported = scene::exchange::importScene(read->scene, { .rate = scene_->timeline().rate, .metres = scene::metres(scene_->length()) });
    for (const std::string& note : read->notes) {
        logger_->get()->warn("import {}: {}", name, note);
    }
    for (const std::string& note : imported.notes) {
        logger_->get()->warn("import {}: {}", name, note);
    }
    if (imported.items.empty() && imported.materials.empty()) {
        return v3d::type::fail("import: " + name + " holds nothing to import");
    }
    if (const std::expected<void, v3d::type::Failure> kept = keepImages(read->scene.images, project_->directory() / TEXTURES, &imported.materials); !kept) {
        return v3d::type::fail("import: " + kept.error().describe());
    }
    std::string message = "imported " + items(imported.items.size());
    if (!imported.materials.empty()) {
        message += " and " + counted(imported.materials.size(), "material", "materials");
    }
    message += " from " + name;
    const std::size_t left = read->notes.size() + imported.notes.size();
    if (left > 0) {
        message += " - " + counted(left, "thing", "things") + " left out, which the log lists";
    }
    return commit(boost::make_shared<command::Import>(scene_, imported, name), message);
}

Outcome Document::readTextures(const boost::filesystem::path& from, const Textures& textures) {
    const std::string said = "read texture set: ";
    v3d::material::textures::Presets presets;
    for (const std::string& fault : presets.add(project_->directory() / TEXTURE_PRESETS)) {
        logger_->get()->warn("{}{}", said, fault);
    }
    std::vector<v3d::material::textures::Preset> turn = presets.defaults();
    if (!textures.preset.empty()) {
        const v3d::material::textures::Preset* const named = presets.named(textures.preset);
        if (named == nullptr) {
            return v3d::type::fail(said + "there is no preset " + textures.preset + ", among " + joined(presets.names()));
        }
        turn = { *named };
    }
    const std::expected<v3d::material::textures::Found, v3d::type::Failure> found = v3d::material::textures::find(from, turn, v3d::colour::Config());
    if (!found) {
        return v3d::type::fail(said + found.error().describe());
    }
    const std::vector<v3d::material::textures::Set>& sets = found->sets;
    auto set = sets.begin();
    if (!textures.set.empty() || sets.size() > 1) {
        set = std::ranges::find(sets, textures.set, &v3d::material::textures::Set::name);
    }
    if (set == sets.end()) {
        std::vector<std::string> names;
        names.reserve(sets.size());
        for (const v3d::material::textures::Set& each : sets) {
            names.push_back(each.name);
        }
        return v3d::type::fail(said + (textures.set.empty() ? "one set is named" : "there is no set " + textures.set) + ", among " + joined(names));
    }
    const command::TextureSet::Made made = command::TextureSet::read(scene_, *set, textures.into);
    if (!made) {
        return v3d::type::fail(said + made.error().reason);
    }
    std::vector<std::string> notes = set->notes;
    notes.insert(notes.end(), found->notes.begin(), found->notes.end());
    for (const std::string& note : notes) {
        logger_->get()->warn("{}{}", said, note);
    }
    if ((*made)->empty()) {
        return Done{ .message = said + "the material holds " + set->name + " already", .undoable = false };
    }
    return commit(*made, [&]() {
        std::string message = "read the texture set " + set->name + " into " + scene_->material((*made)->material())->name + ", by the preset " + set->preset;
        if (!notes.empty()) {
            message += " - " + counted(notes.size(), "note", "notes") + ", which the log lists";
        }
        return message;
    });
}

Outcome Document::key(const scene::Items& items, int frame) {
    const boost::shared_ptr<command::Key> command = boost::make_shared<command::Key>(scene_, command::Key::every(items), static_cast<float>(frame));
    if (command->empty()) {
        return v3d::type::fail("a key is set on items, and none was given");
    }
    return commit(command, "set a key at frame " + std::to_string(frame));
}

Outcome Document::autoKey(bool on) {
    if (scene_->timeline().autoKey == on) {
        return v3d::type::fail(on ? "auto key is already on" : "auto key is already off");
    }
    scene::Timeline wanted = scene_->timeline();
    wanted.autoKey = on;
    return commit(boost::make_shared<command::Timeline>(scene_, wanted, on ? "auto key on" : "auto key off"), on ? "turned auto key on" : "turned auto key off");
}

Outcome Document::timing(float rate, int start, int end) {
    scene::Timeline wanted = scene_->timeline();
    if (wanted.rate == rate && wanted.start == start && wanted.end == end) {
        return v3d::type::fail("the frame rate and range are unchanged");
    }
    wanted.rate = rate;
    wanted.start = start;
    wanted.end = end;
    // the change holds the frame within the new range, as the command does. A range that
    // runs backwards holds no frame, and is refused below
    if (start <= end) {
        wanted.frame = std::clamp(wanted.frame, start, end);
    }
    if (!wanted.valid()) {
        return v3d::type::fail("a frame rate is a positive number, and a range runs forwards");
    }
    return commit(boost::make_shared<command::Timeline>(scene_, wanted, "frame range"), "set frames " + std::to_string(start) + " to " + std::to_string(end));
}

Outcome Document::moveKeys(const std::vector<scene::FrameKey>& keys, int offset) {
    if (offset == 0) {
        return v3d::type::fail("the keys are already there");
    }
    const boost::shared_ptr<command::Keys> command = command::Keys::shift(scene_, keys, static_cast<float>(offset));
    if (command->empty()) {
        return v3d::type::fail("a key is moved when one is chosen, and none was");
    }
    const auto frames = static_cast<std::size_t>(offset < 0 ? -offset : offset);
    return commit(command, "moved " + Document::keys(command->count()) + " " + counted(frames, "frame", "frames") + (offset < 0 ? " earlier" : " later"));
}

Outcome Document::deleteKeys(const std::vector<scene::FrameKey>& keys) {
    const boost::shared_ptr<command::Keys> command = command::Keys::remove(scene_, keys);
    if (command->empty()) {
        return v3d::type::fail("a key is deleted when one is chosen, and none was");
    }
    return commit(command, "deleted " + Document::keys(command->count()));
}

Outcome Document::reshape(unsigned int item, const std::string& path, const v3d::animation::Curve& curve) {
    const boost::shared_ptr<command::Keys> command = command::Keys::replace(scene_, item, path, curve);
    if (command->empty()) {
        return v3d::type::fail("the curve " + path + " is already that shape, or there is no such curve");
    }
    return commit(command, "edited " + path);
}

Outcome Document::interpolate(const std::vector<scene::CurveKey>& keys, v3d::animation::Curve::Interpolation interpolation) {
    if (keys.empty()) {
        return v3d::type::fail("interpolation: it is set on keys, and none was given");
    }
    for (const scene::CurveKey& key : keys) {
        const boost::shared_ptr<command::Keys> one = command::Keys::interpolate(scene_, { key }, interpolation);
        if (one->count() == 0) {
            const boost::shared_ptr<scene::item::Item> item = scene_->item(key.item);
            const std::string named = item ? item->name() : "an item not in the scene";
            const std::string owner = key.path.empty() ? named : named + "'s " + key.path;
            return v3d::type::fail(std::format("interpolation: {} has no key on frame {:g}", owner, key.frame));
        }
    }
    const boost::shared_ptr<command::Keys> command = command::Keys::interpolate(scene_, keys, interpolation);
    const std::string named(command::name(interpolation));
    if (command->empty()) {
        return Done{ .message = "every key given is " + named + " already", .undoable = false };
    }
    return commit(command, "made " + Document::keys(command->count()) + " " + named);
}

Outcome Document::settings(const scene::RenderSettings& settings) {
    if (settings == scene_->renderSettings()) {
        return v3d::type::fail("the render settings are unchanged");
    }
    return commit(boost::make_shared<command::Settings>(scene_, settings), "changed the render settings");
}

Outcome Document::reparent(const boost::shared_ptr<scene::item::Item>& item, const boost::shared_ptr<scene::item::Item>& parent) {
    const scene::CutOff cut = scene::cutOff(*scene_, item, parent);
    if (!cut.empty() && !scene::figureWith(*scene_, parent)) {
        return v3d::type::fail("parent: " + bearing(*item, cut));
    }
    const boost::shared_ptr<command::Parent> command = boost::make_shared<command::Parent>(scene_, command::Parent::Move{ .item = item, .parent = parent });
    if (!command->refused().empty()) {
        return v3d::type::fail("parent: " + item->name() + " cannot go to another figure, since " + command->refused());
    }
    if (command->empty()) {
        return v3d::type::fail("parent: " + item->name() + " cannot go there, or is there already");
    }
    const std::string along = cut.slots.empty() ? "" : ", with " + counted(cut.slots.size(), "slot", "slots");
    return commit(command, parent ? "put " + item->name() + " beneath " + parent->name() + along : "took " + item->name() + " from its parent");
}

Outcome Document::renders(const scene::Items& items, bool shown) {
    std::vector<command::Show::Change> changes;
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        changes.push_back({ .item = item, .shown = { .views = item->shown().views, .renders = shown } });
    }
    const boost::shared_ptr<command::Show> command = boost::make_shared<command::Show>(scene_, changes, "shown in renders");
    if (command->empty()) {
        return v3d::type::fail(shown ? "shown in renders: everything given is shown already" : "shown in renders: nothing given is shown");
    }
    return commit(command, (shown ? "showed " : "left out ") + Document::items(items.size()) + (shown ? " in renders" : " of renders"));
}

Outcome Document::units(scene::Length unit) {
    if (unit == scene_->length()) {
        return v3d::type::fail("the scene's unit of length is already " + std::string(scene::name(unit)));
    }
    return commit(boost::make_shared<command::Units>(scene_, unit), "set the unit of length to " + std::string(scene::name(unit)));
}

Outcome Document::makeUnique(const scene::Items& items) {
    const boost::shared_ptr<command::Unique> command = boost::make_shared<command::Unique>(scene_, items);
    if (command->empty()) {
        return v3d::type::fail("make unique: no mesh given shares its geometry");
    }
    return commit(command, "gave " + Document::items(command->size()) + " geometry of " + (command->size() == 1 ? "its" : "their") + " own");
}

Outcome Document::reorder(const scene::Items& items, scene::item::Item::Order order, command::Reorder::Keep keep) {
    const std::string named(scene::item::name(order));
    if (items.empty()) {
        return v3d::type::fail("rotation order: an order is given to items, and none was given");
    }
    const auto flat = [](const boost::shared_ptr<scene::item::Item>& item) { return item && item->kind() == scene::item::Item::Kind::Joint2D; };
    if (std::ranges::all_of(items, flat)) {
        return v3d::type::fail("rotation order: a 2D joint turns through one angle, and has no order");
    }
    const boost::shared_ptr<command::Reorder> command = boost::make_shared<command::Reorder>(scene_, items, order, keep);
    if (command->empty()) {
        return v3d::type::fail("rotation order: everything given turns in " + named + " already");
    }
    const std::string kept = keep == command::Reorder::Keep::Pose ? ", keeping the pose" : ", keeping the angles";
    return commit(command, "gave " + Document::items(command->size()) + " the rotation order " + named + kept);
}

Outcome Document::place(const scene::Items& items, const command::Placing& placing) {
    if (items.empty()) {
        return v3d::type::fail("place: a placement is set on items, and none was given");
    }
    if (!placing.translation && !placing.rotation && !placing.scale) {
        return v3d::type::fail("place: give a translation, a rotation or a scale");
    }
    const std::expected<boost::shared_ptr<command::Command>, v3d::type::Failure> placed = command::place(scene_, items, placing);
    if (!placed) {
        return std::unexpected(placed.error());
    }
    if (!*placed) {
        return Done{ .message = "everything given stands where the values put it already", .undoable = false };
    }
    history_->push(*placed);
    const char* space = placing.space == command::Placing::Space::Scene ? " in the scene's space" : "";
    return Done{ .message = "placed " + Document::items(items.size()) + space, .undoable = true };
}

Outcome Document::rename(const boost::shared_ptr<scene::item::Item>& item, const std::string& name) {
    if (!item) {
        return v3d::type::fail("rename: an item is renamed, and none was given");
    }
    if (name.empty()) {
        return v3d::type::fail("rename: a name is given");
    }
    const std::string was = item->name();
    const std::string unique = scene_->available(name, *item);
    if (unique == was) {
        return Done{ .message = "rename: " + was + " has that name already", .undoable = false };
    }
    const command::Edit::Values before = command::Edit::of(*item);
    item->name(unique);
    history_->push(boost::make_shared<command::Edit>(item, before, "rename"));
    return Done{ .message = "renamed " + was + " to " + unique, .undoable = true };
}

Outcome Document::set(const scene::Items& items, const std::string& path, float value) {
    if (items.empty()) {
        return v3d::type::fail("set: a value is set on items, and none was given");
    }
    if (!std::isfinite(value)) {
        return v3d::type::fail("set: " + path + " takes a finite number");
    }
    // every item is checked before any is set, so a refusal sets nothing
    struct Planned final {
        boost::shared_ptr<scene::item::Item> item;
        scene::Pose from;
        scene::Pose to;
    };
    const scene::evaluation::Evaluation shown = scene_->evaluate();
    std::vector<Planned> planned;
    bool changes = false;
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        const bool given = std::ranges::any_of(planned, [&item](const Planned& each) { return each.item == item; });
        if (!item || given) {
            continue;
        }
        if (!scene::declares(*item, path)) {
            return v3d::type::fail("set: " + item->name() + " has no " + path);
        }
        const scene::Pose from = shown.pose(*item);
        const std::map<std::string, float> was = scene::values(item->kind(), from, glm::vec3(0.0F));
        std::map<std::string, float> wanted = was;
        wanted[path] = value;
        const scene::Pose to = scene::posed(item->kind(), from, wanted);
        if (!scene::valid(*item, to)) {
            return v3d::type::fail("set: " + std::format("{}", value) + " is not a " + path + " " + item->name() + " can take");
        }
        changes = changes || !scene::changed(was, scene::values(item->kind(), to, glm::vec3(0.0F))).empty();
        planned.push_back({ .item = item, .from = from, .to = to });
    }
    if (!changes) {
        return Done{ .message = "set: everything given holds that " + path + " already", .undoable = false };
    }
    std::vector<command::Edit::Change> edits;
    std::vector<command::Keyed::Change> keyed;
    for (const Planned& each : planned) {
        const command::Edit::Values before = command::Edit::of(*each.item);
        command::Edit::Values after = before;
        after.pose = each.to;
        command::Edit::apply(each.item.get(), after);
        edits.push_back({ .item = each.item, .before = before, .after = command::Edit::of(*each.item) });
        keyed.push_back({ .item = each.item, .before = each.from, .after = scene::pose(*each.item) });
    }
    history_->push(command::Keyed::record(scene_, boost::make_shared<command::Edit>(edits, "set " + path), keyed));
    return Done{ .message = "set " + path + " on " + Document::items(planned.size()), .undoable = true };
}

Outcome Document::deform(const command::Deform::Made& made) {
    if (!made) {
        return std::unexpected(made.error());
    }
    if ((*made)->empty()) {
        return Done{ .message = (*made)->said(), .undoable = false };
    }
    return commit(*made, (*made)->said());
}

/**
 **/
Outcome Document::moveParts(scene::item::Component kind, const glm::vec3& offset) {
    selection::SelectMask mask = selection::SelectMask::Vertex;
    switch (kind) {
        case scene::item::Component::Vertex:
            break;
        case scene::item::Component::Edge:
            mask = selection::SelectMask::Edge;
            break;
        case scene::item::Component::Face:
            mask = selection::SelectMask::Face;
            break;
        case scene::item::Component::Handle:
            mask = selection::SelectMask::Handle;
            break;
    }
    manipulator::Target target = manipulator::Target::selected(*scene_, mask);
    if (target.empty()) {
        return v3d::type::fail("move: no parts are selected");
    }
    if (!std::isfinite(offset.x) || !std::isfinite(offset.y) || !std::isfinite(offset.z)) {
        return v3d::type::fail("move: an offset is three finite numbers");
    }
    if (offset == glm::vec3(0.0F)) {
        return Done{ .message = "move: an offset of nothing moves nothing", .undoable = false };
    }
    std::vector<command::Vertex::Change> changes;
    for (const manipulator::Target::Part& part : target.parts()) {
        changes.push_back({ .part = part, .before = command::Vertex::Shape::of(part), .after = {} });
    }
    std::vector<command::Vertex::CurveChange> curves;
    for (const manipulator::Target::CurvePart& part : target.curves()) {
        curves.push_back({ .part = part, .before = command::Vertex::Outline::of(part), .after = {} });
    }
    std::vector<command::Vertex::FigureChange> figures;
    for (const manipulator::FigurePart& part : target.figures()) {
        figures.push_back({ .figure = part.figure, .before = part.figure->setup(), .after = {} });
    }
    target.offset(offset);
    for (command::Vertex::Change& change : changes) {
        change.after = command::Vertex::Shape::of(change.part);
    }
    for (command::Vertex::CurveChange& change : curves) {
        change.after = command::Vertex::Outline::of(change.part);
    }
    for (command::Vertex::FigureChange& change : figures) {
        change.after = change.figure->setup();
    }
    history_->push(boost::make_shared<command::Vertex>(changes, curves, figures, "move"));
    return Done{ .message = "moved the selected parts", .undoable = true };
}

Outcome Document::splitEdges() {
    return record(history_.get(), command::splitEdges(scene_), {.name = "split edge", .done = "split the selected edges"});
}

Outcome Document::splitFace() {
    return record(history_.get(), command::splitFace(scene_), {.name = "split face", .done = "split a face between the selected vertices"});
}

Outcome Document::mergeVertices() {
    return record(history_.get(), command::mergeVertices(scene_), {.name = "merge vertices", .done = "merged the selected vertices"});
}

Outcome Document::extrudeFaces() {
    return record(history_.get(), command::extrudeFaces(scene_), {.name = "extrude face", .done = "extruded the selected faces"});
}

Outcome Document::insetFaces() {
    return record(history_.get(), command::insetFaces(scene_), {.name = "inset face", .done = "inset the selected faces"});
}

Outcome Document::shade(bool flat) {
    return flat ? record(history_.get(), command::shade(scene_, true), {.name = "shade flat", .done = "made the selected faces flat"}) :
        record(history_.get(), command::shade(scene_, false), {.name = "shade smooth", .done = "made the selected faces smooth"});
}

Outcome Document::sharpen(bool sharp) {
    return sharp ? record(history_.get(), command::sharpen(scene_, true), {.name = "mark sharp", .done = "made the selected edges sharp"}) :
        record(history_.get(), command::sharpen(scene_, false), {.name = "clear sharp", .done = "made the selected edges smooth"});
}

Outcome Document::crease(scene::item::Component kind, float sharpness) {
    const std::string parts = kind == scene::item::Component::Vertex ? "vertices" : "edges";
    if (sharpness <= 0.0F) {
        return record(history_.get(), command::crease(scene_, kind, 0.0F), {.name = "clear crease", .done = "cleared the crease of the selected " + parts});
    }
    return record(history_.get(), command::crease(scene_, kind, sharpness), {.name = "crease", .done = "creased the selected " + parts});
}

Outcome Document::colour(scene::item::Component kind, const glm::vec3& colour) {
    const std::string parts = kind == scene::item::Component::Face ? "faces" : "vertices";
    return record(history_.get(), command::colour(scene_, kind, colour), {.name = "color", .done = "painted the selected " + parts});
}

Outcome Document::projectUvs(const command::UvRect& rect) {
    return record(history_.get(), command::projectUvs(scene_, rect), {.name = "project uvs", .done = "projected the UVs of the selected faces"});
}

Outcome Document::createMaterial(const std::string& name) {
    const boost::shared_ptr<command::Material> made = command::Material::create(scene_, name);
    return commit(made, [this, &made]() { return "created the material " + scene_->material(made->id())->name; });
}

Outcome Document::duplicateMaterial(const v3d::material::Id& material) {
    return alter(command::Material::duplicate(scene_, material), {.name = "duplicate material", .done = "duplicated the material"}, "");
}

Outcome Document::renameMaterial(const v3d::material::Id& material, const std::string& name) {
    if (name.empty()) {
        return v3d::type::fail("rename material: a name is given");
    }
    return alter(command::Material::rename(scene_, material, name), {.name = "rename material", .done = "renamed the material " + name},
        "it has that name already");
}

Outcome Document::deleteMaterial(const v3d::material::Id& material) {
    return alter(command::Material::remove(scene_, material), {.name = "delete material", .done = "deleted the material"}, "");
}

Outcome Document::setMaterialInput(const v3d::material::Id& material, const command::Material::Address& address,
    const std::optional<v3d::material::Input>& input) {
    return alter(command::Material::set(scene_, material, address, input),
        {.name = "set material input", .done = (input ? "set " : "cleared ") + address.input}, address.input + " is as it was asked to be already");
}

Outcome Document::addPatternNode(const v3d::material::Id& material, const command::Pattern::Node& node) {
    return alter(command::Pattern::add(scene_, material, node), {.name = "add node", .done = "added a node of " + node.definition}, "");
}

Outcome Document::removePatternNodes(const v3d::material::Id& material, const std::vector<command::Pattern::Address>& nodes) {
    return alter(command::Pattern::remove(scene_, material, nodes),
        {.name = "delete nodes", .done = "deleted " + counted(nodes.size(), "node", "nodes")}, "no node is given");
}

Outcome Document::renamePatternNode(const v3d::material::Id& material, const std::string& node, const std::string& name) {
    return alter(command::Pattern::rename(scene_, material, node, name), {.name = "rename node", .done = "renamed the node " + node},
        "it has that name already");
}

Outcome Document::movePatternNodes(const v3d::material::Id& material, const std::vector<command::Pattern::Place>& places) {
    return alter(command::Pattern::move(scene_, material, places),
        {.name = "move nodes", .done = "moved " + counted(places.size(), "node", "nodes")}, "they are there already");
}

Outcome Document::linkPatterns(const v3d::material::Id& material, const command::Pattern::Links& links) {
    return alter(command::Pattern::link(scene_, material, links),
        {.name = "link nodes", .done = links.fed ? "linked " + links.fed->input : std::string("unlinked the input")}, "the links are as they were asked to be");
}

Outcome Document::alter(const command::Material::Made& made, const Said& said, const std::string& unchanged) {
    if (!made) {
        return v3d::type::fail(said.name + ": " + made.error().reason);
    }
    if ((*made)->empty()) {
        return Done{ .message = said.name + ": " + unchanged, .undoable = false };
    }
    return commit(*made, said.done);
}

Outcome Document::assignMaterial(const scene::Items& items, const v3d::material::Id& material) {
    const std::string name = material.nil() ? "clear material" : "assign material";
    return wear(command::Look::assign(scene_, items, material), {.name = name, .done = "changed the material of the given meshes"},
        "everything given wears that already");
}

Outcome Document::assignMaterialToFaces(const v3d::material::Id& material) {
    const std::string name = material.nil() ? "clear material" : "assign material";
    return wear(command::Look::assignFaces(scene_, material), {.name = name, .done = "changed the material of the selected faces"},
        "the selected faces wear that already");
}

Outcome Document::renameSlot(const boost::shared_ptr<scene::item::Mesh>& item, const command::Look::Renaming& renaming) {
    return wear(command::Look::renameSlot(scene_, item, renaming), {.name = "rename material slot", .done = "renamed the material slot " + renaming.slot},
        renaming.slot + " has that name already");
}

Outcome Document::removeSlot(const boost::shared_ptr<scene::item::Mesh>& item, const std::string& slot) {
    return wear(command::Look::removeSlot(scene_, item, slot), {.name = "remove material slot", .done = "removed the material slot " + slot}, "");
}

Outcome Document::wear(const command::Look::Made& made, const Said& said, const std::string& unchanged) {
    if (!made) {
        return v3d::type::fail(said.name + ": " + made.error().reason);
    }
    if ((*made)->empty()) {
        return Done{ .message = said.name + ": " + unchanged, .undoable = false };
    }
    return commit(*made, said.done);
}

Outcome Document::undo() {
    const boost::shared_ptr<command::Command> command = history_->undo();
    if (!command) {
        return v3d::type::fail("nothing to undo");
    }
    return Done{ .message = "undo " + command->name() };
}

Outcome Document::redo() {
    const boost::shared_ptr<command::Command> command = history_->redo();
    if (!command) {
        return v3d::type::fail("nothing to redo");
    }
    return Done{ .message = "redo " + command->name(), .undoable = true };
}

void Document::goTo(int frame) {
    const scene::Timeline& timeline = scene_->timeline();
    scene_->frame(std::clamp(frame, timeline.start, timeline.end));
}

std::expected<void, v3d::type::Failure> Document::open(const boost::filesystem::path& manifest) {
    if (std::expected<void, v3d::type::Failure> opened = project_->open(manifest, scene_); !opened) {
        return opened;
    }
    sinceAutosave_ = 0;
    // the history describes the scene that was replaced, so none of it can be undone against
    // the new one. Clearing it also marks the new scene as saved
    history_->clear();
    return {};
}

std::expected<void, v3d::type::Failure> Document::save() {
    if (std::expected<void, v3d::type::Failure> saved = project_->save(scene_); !saved) {
        return saved;
    }
    history_->markSaved();
    return {};
}

void Document::tick(unsigned int delta) {
    sinceAutosave_ += delta;
    if (sinceAutosave_ < autosaveInterval) {
        return;
    }
    sinceAutosave_ = 0;
    // nothing asked for an autosave, so one that fails is only logged. The next one tries again
    if (history_->dirty()) {
        if (const std::expected<void, v3d::type::Failure> saved = project_->autosave(scene_); !saved) {
            logger_->get()->warn("Autosave failed: {}", saved.error().describe());
        }
    }
}

bool Document::recoverable() const {
    return project_->recoverable();
}

std::expected<void, v3d::type::Failure> Document::recover() {
    if (std::expected<void, v3d::type::Failure> recovered = project_->recover(scene_); !recovered) {
        return recovered;
    }
    // what was recovered is not what the project holds
    history_->clear();
    history_->markUnsaved();
    return {};
}

void Document::discardRecovery() {
    project_->discardRecovery();
}

void Document::close() {
    if (!history_->dirty()) {
        project_->discardRecovery();
    }
}

Outcome Document::exportRib(const boost::filesystem::path& file, const v3d::type::camera::Profile& from,
    const std::string& picture) {
    // a project's directory is made when the project is first saved, so an export before then
    // makes it
    boost::system::error_code made;
    boost::filesystem::create_directories(file.parent_path(), made);
    std::ofstream stream(file.string().c_str());
    if (!stream.is_open()) {
        return v3d::type::fail("could not write " + file.string());
    }
    const std::expected<void, v3d::type::Failure> written =
        writeShot(&stream, *scene_, scene_->evaluate(), from, render::RIBExportVisitor::Output{ .settings = scene_->renderSettings(), .file = picture });
    if (!written) {
        return v3d::type::fail("could not write " + file.string() + ": " + written.error().describe());
    }
    return Done{ .message = "exported " + items(scene_->count()) + " to " + file.string() };
}

Outcome Document::exportScene(const boost::filesystem::path& file) {
    const std::string name = file.filename().string();
    std::string extension = file.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    const bool gltf = extension == ".gltf" || extension == ".glb";
    const bool usd = extension == ".usd" || extension == ".usda" || extension == ".usdc" || extension == ".usdz";
    if (!gltf && !usd) {
        return v3d::type::fail("export: " + name + " is neither glTF nor USD");
    }
    // a project's directory is made when the project is first saved, so an export before then
    // makes it
    boost::system::error_code made;
    boost::filesystem::create_directories(file.parent_path(), made);
    const scene::exchange::Export exported = scene::exchange::exportScene(*scene_,
        { .motion = gltf ? scene::exchange::Baking::Motion::Targets : scene::exchange::Baking::Motion::Points });
    const auto colours = boost::make_shared<const v3d::colour::Config>();
    const v3d::interchange::MaterialTools tools{ .materialx = v3d::moya::runtimeDirectory() / v3d::moya::material::Library::kDirectory,
        .convert = [colours](const glm::vec3& colour, const std::string& space) { return v3d::material::textures::toRec709(colour, space, *colours); },
        .compose = [colours](const v3d::material::Composition& composition) { return v3d::material::textures::compose(composition, *colours); } };
    const std::expected<std::vector<std::string>, v3d::type::Failure> written = gltf
        ? v3d::interchange::gltf::write(exported.scene, file.string(), tools)
        : v3d::interchange::usd::write(exported.scene, file.string(), scene::metres(scene_->length()), tools);
    if (!written) {
        return v3d::type::fail("export: " + written.error().describe());
    }
    for (const std::string& note : exported.notes) {
        logger_->get()->warn("export {}: {}", name, note);
    }
    for (const std::string& note : *written) {
        logger_->get()->warn("export {}: {}", name, note);
    }
    for (const std::string& note : exported.baked) {
        logger_->get()->warn("export {}: {}", name, note);
    }
    std::string lost = exported.baked.empty() ? "" : counted(exported.baked.size(), "deformer", "deformers") + " baked";
    if (const std::size_t left = exported.notes.size() + written->size(); left > 0) {
        lost += (lost.empty() ? "" : " and ") + counted(left, "thing", "things") + " left out";
    }
    std::string message = "exported " + items(scene_->count()) + " to " + name;
    if (!lost.empty()) {
        message += " - " + lost + ", which the log lists";
    }
    return Done{ .message = message };
}

std::string Document::joined(const std::vector<std::string>& names) {
    std::string made;
    for (const std::string& name : names) {
        made += (made.empty() ? "" : ", ") + name;
    }
    return made;
}

std::string Document::items(std::size_t count) {
    return counted(count, "item", "items");
}

std::string Document::keys(std::size_t count) {
    return counted(count, "key", "keys");
}

std::string Document::titled(const std::string& kind) {
    std::string title = kind;
    bool start = true;
    for (char& letter : title) {
        if (start) {
            letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
        }
        start = letter == ' ';
    }
    return title;
}

Outcome Document::commit(const boost::shared_ptr<command::Command>& command, const std::function<std::string()>& said) {
    command->redo();
    history_->push(command);
    return Done{ .message = said(), .undoable = true };
}

Outcome Document::commit(const boost::shared_ptr<command::Command>& command, const std::string& said) {
    return commit(command, [&said]() { return said; });
}

Outcome Document::record(command::Stack* history, const command::Assigned& assigned, const Said& said) {
    if (!assigned) {
        return v3d::type::fail(said.name + ": " + assigned.error().reason);
    }
    if (!*assigned) {
        return Done{ .message = said.name + ": the selected parts hold the value already", .undoable = false };
    }
    history->push(*assigned);
    return Done{ .message = said.done, .undoable = true };
}

Outcome Document::record(command::Stack* history, const command::Modelled& modelled, const Said& said) {
    if (!modelled) {
        return v3d::type::fail(said.name + ": " + modelled.error().reason);
    }
    history->push(*modelled);
    const std::size_t targets = (*modelled)->targets();
    const std::string carried = targets == 0 ? "" : ", and carried " + counted(targets, "blend shape target", "blend shape targets");
    return Done{ .message = said.done + carried, .undoable = true };
}

};  // namespace v3d::editor::document
