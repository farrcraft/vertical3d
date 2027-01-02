/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mirrored.h"

#include <api/brep/weight/Groups.h>
#include <api/type/Transform.h>
#include <vertical3d/src/command/chain/Images.h>
#include <vertical3d/src/command/Insert.h>
#include <vertical3d/src/scene/constraint/Aim.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/Kind.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/constraint/Parent.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>

#include "Names.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::constraint {

namespace {

using scene::constraint::Constraint;
using scene::constraint::Kind;
using scene::item::Item;

boost::shared_ptr<Item> numbered(const scene::Scene& scene, std::int64_t id) {
    const auto found = std::ranges::find(scene.items(), id, [](const boost::shared_ptr<Item>& each) { return each->documentId(); });
    return found == scene.items().end() ? nullptr : *found;
}

/**
 * What the image of a constraint reads where the original reads an item.
 **/
boost::shared_ptr<Item> beside(const scene::Scene& scene, const chain::Images& images, const boost::shared_ptr<Item>& read) {
    if (const boost::shared_ptr<Item> image = images.imageOf(*read)) {
        return image;
    }
    const std::optional<std::string> opposite = v3d::brep::weight::oppositeOf(read->name());
    const boost::shared_ptr<Item> found = opposite ? scene.named(*opposite) : nullptr;
    return found && found->kind() == read->kind() ? found : read;
}

std::int64_t beside(const scene::Scene& scene, const chain::Images& images, std::int64_t id) {
    const boost::shared_ptr<Item> read = numbered(scene, id);
    return read ? beside(scene, images, read)->documentId() : id;
}

glm::vec3 read(const Kind::Numbers& numbers, const std::string& group) {
    return glm::vec3(numbers.at(group + ".x"), numbers.at(group + ".y"), numbers.at(group + ".z"));
}

void write(Kind::Numbers* numbers, const std::string& group, const glm::vec3& value) {
    (*numbers)[group + ".x"] = value.x;
    (*numbers)[group + ".y"] = value.y;
    (*numbers)[group + ".z"] = value.z;
}

/**
 * Mirror a parent constraint's offset.
 *
 * An image's own axes run the other way from those of the mirror image, each of the three. With
 * both ends turned so, the offset keeps its turn and its scale. The offset from an item that is
 * not an image is worked out from where that item is.
 **/
void mirrorOffset(const scene::Scene& scene, const chain::Images& images, const Constraint& original, Kind::Numbers* numbers) {
    const boost::shared_ptr<Item> target = numbered(scene, original.target);
    const glm::vec3 position = read(*numbers, "offset.translation");
    if (!target || images.imageOf(*target)) {
        write(numbers, "offset.translation", -position);
        return;
    }
    const glm::vec3 degrees = read(*numbers, "offset.rotation");
    const v3d::type::Transform offset{ .position = position, .rotation = scene::fromEuler(degrees, Item::Order::XYZ), .scale = read(*numbers, "offset.scale") };
    glm::mat4 turned(-1.0F);
    turned[3] = glm::vec4(0.0F, 0.0F, 0.0F, 1.0F);
    const glm::mat4 other = images.atRest(*beside(scene, images, target)).world;
    const glm::mat4 stood = images.across(*numbered(scene, original.items.front())) * images.atRest(*target).world * offset.matrix() * turned;
    const float volume = glm::determinant(glm::mat3(other)) * glm::determinant(glm::mat3(stood));
    if (!std::isfinite(volume) || volume == 0.0F) {
        return;     // what is scaled to nothing has no place to measure from
    }
    const v3d::type::Transform made = scene::evaluation::placement(glm::inverse(other) * stood);
    write(numbers, "offset.translation", made.position);
    write(numbers, "offset.rotation", scene::eulerNear(made.rotation, glm::vec3(0.0F), Item::Order::XYZ));
    write(numbers, "offset.scale", made.scale);
}

};  // namespace

/**
 **/
std::optional<scene::constraint::List> mirrored(scene::Scene* scene, const chain::Images& images) {
    const scene::constraint::List list = scene->constraints();
    const auto imaged = [&](const Constraint& each) {
        return std::ranges::all_of(each.items, [&](std::int64_t id) { return images.imageOf(*numbered(*scene, id)) != nullptr; });
    };
    if (std::ranges::none_of(list.constraints(), imaged)) {
        return std::nullopt;
    }
    std::int64_t next = scene->nextDocumentId();
    for (const Insert::Entry& entry : images.entries()) {
        entry.item->documentId(next++);
    }
    scene::constraint::List made = list;
    std::size_t place = 0;
    for (const Constraint& original : list.constraints()) {
        place++;
        if (!imaged(original)) {
            continue;
        }
        Constraint image = original;
        image.id = next++;
        image.name = available(made, v3d::brep::weight::oppositeOf(original.name).value_or(original.name));
        image.items.clear();
        std::ranges::transform(original.items, std::back_inserter(image.items),
            [&](std::int64_t id) { return images.imageOf(*numbered(*scene, id))->documentId(); });
        image.target = beside(*scene, images, original.target);
        image.pole = beside(*scene, images, original.pole);
        if (original.kind->name() == scene::constraint::Parent::NAME) {
            mirrorOffset(*scene, images, original, &image.numbers);
        } else if (original.kind->name() == scene::constraint::Aim::NAME) {
            for (const char* direction : { "axis", "up" }) {
                write(&image.numbers, direction, -read(image.numbers, direction));
            }
        }
        made.add(image);
        made.reorder(image.id, place);
        place++;
    }
    scene->nextDocumentId(next);
    return made;
}

};  // namespace v3d::editor::command::constraint
