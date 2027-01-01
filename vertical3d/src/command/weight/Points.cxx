/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Points.h"

#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Transfer.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/mesh/Freed.h>
#include <vertical3d/src/command/figure/mesh/Seams.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "Change.h"
#include "Mirroring.h"
#include "Target.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::editor::command::weight {

namespace {

namespace brep = v3d::brep;
using Said = std::expected<std::string, v3d::type::Failure>;
using Places = std::expected<std::vector<brep::Index>, v3d::type::Failure>;

/**
 * Change the weights of the points that no weld holds, leaving some groups as they are.
 **/
using Weigh = std::function<brep::Assigned(brep::BRep* mesh, const std::vector<brep::Index>& points, const std::vector<brep::Index>& locked)>;

/**
 * The same for one group, whose place is given.
 **/
using WeighGroup = std::function<brep::Assigned(brep::BRep* mesh, brep::Index group, const std::vector<brep::Index>& points, const std::vector<brep::Index>& locked)>;

/**
 * Make a change to points that no weld holds.
 **/
using MakeFree = std::function<Change::Made(const Points& points)>;

/**
 * The places of the groups that are locked, or why one is not a group.
 **/
Places places(const Change::Subject& subject, const brep::BRep& mesh, const std::vector<std::string>& groups) {
    std::vector<brep::Index> found;
    for (const std::string& group : groups) {
        const std::expected<brep::Index, v3d::type::Failure> place = subject.placeOf(mesh, group);
        if (!place) {
            return std::unexpected(place.error());
        }
        found.push_back(*place);
    }
    return found;
}

/**
 * Scale the points' weights to sum to one, when the change asks for it.
 *
 * @param changed the one group that was changed, which gives way only once the others cannot
 **/
brep::Assigned complete(brep::BRep* mesh, const Points& points, const std::vector<brep::Index>& locked, const std::optional<brep::Index>& changed) {
    if (!points.whole) {
        return true;
    }
    if (changed) {
        std::vector<brep::Index> held = locked;
        held.push_back(*changed);
        if (brep::Assigned shared = brep::weight::normalize(*mesh, points.points, held); !shared) {
            return shared;
        }
    }
    return brep::weight::normalize(*mesh, points.points, locked);
}

/**
 * Make a change to the points that no weld holds, and say which mesh weighs the others.
 * @param name what the change is called, which begins a refusal
 **/
Change::Made ofFree(const Change::Subject& subject, const std::string& name, const Points& points, const MakeFree& make) {
    if (!subject.part) {
        return make(points);
    }
    const auto freed = subject.attachment().and_then([&](const scene::item::flat::Attachment* held) {
        return figure::mesh::freeOf(subject.part->figure->setup(), *held, points.points);
    });
    if (!freed) {
        return v3d::type::fail(name + ": " + freed.error().reason);
    }
    return make({ .points = freed->points, .locked = points.locked, .whole = points.whole }).transform([&freed](const boost::shared_ptr<Change>& made) {
        made->also(freed->said);
        return made;
    });
}

/**
 * Make a change to any of the points' groups.
 * @param said what the change did, in words
 **/
Change::Made weigh(const Change::Subject& subject, const std::string& name, const Points& given, const std::string& said, const Weigh& edit) {
    return ofFree(subject, name, given, [&](const Points& points) {
        return Change::make(subject, name, [&](brep::BRep* mesh) -> Said {
            return places(subject, *mesh, points.locked).and_then([&](const std::vector<brep::Index>& locked) {
                return edit(mesh, points.points, locked).and_then([&](bool /*changed*/) { return complete(mesh, points, locked, std::nullopt); });
            }).transform([&said, &subject](bool /*changed*/) { return said + " of " + subject.name(); });
        });
    });
}

/**
 * Make a change to one of the points' groups.
 **/
Change::Made weighGroup(const Change::Subject& subject, const std::string& name, const Points& given, const std::string& group,
    const WeighGroup& edit) {
    return ofFree(subject, name, given, [&](const Points& points) {
        return Change::make(subject, name, [&](brep::BRep* mesh) -> Said {
            const std::expected<brep::Index, v3d::type::Failure> place = subject.placeOf(*mesh, group);
            if (!place) {
                return std::unexpected(place.error());
            }
            return places(subject, *mesh, points.locked).and_then([&](const std::vector<brep::Index>& locked) {
                return edit(mesh, *place, points.points, locked).and_then([&](bool /*changed*/) { return complete(mesh, points, locked, *place); });
            }).transform([&](bool /*changed*/) { return "changed the weights of " + subject.name() + " in " + group; });
        });
    });
}

};  // namespace

/**
 **/
Change::Made set(const Change::Subject& subject, const Points& points, const std::string& group, float weight) {
    return weighGroup(subject, "set weights", points, group, [&](brep::BRep* mesh, brep::Index place, const auto& free, const auto& locked) {
        return brep::weight::set(*mesh, free, place, weight, locked);
    });
}

/**
 **/
Change::Made add(const Change::Subject& subject, const Points& points, const std::string& group, float amount) {
    return weighGroup(subject, "add to weights", points, group, [&](brep::BRep* mesh, brep::Index place, const auto& free, const auto& locked) {
        return brep::weight::add(*mesh, free, place, amount, locked);
    });
}

/**
 **/
Change::Made scale(const Change::Subject& subject, const Points& points, const std::string& group, float factor) {
    return weighGroup(subject, "scale weights", points, group, [&](brep::BRep* mesh, brep::Index place, const auto& free, const auto& locked) {
        return brep::weight::scale(*mesh, free, place, factor, locked);
    });
}

/**
 **/
Change::Made normalize(const Change::Subject& subject, const Points& points) {
    return weigh(subject, "normalize weights", points, "normalized the weights", [&](brep::BRep* mesh, const auto& free, const auto& locked) {
        return brep::weight::normalize(*mesh, free, locked);
    });
}

/**
 **/
Change::Made limit(const Change::Subject& subject, const Points& points, std::size_t count) {
    return weigh(subject, "limit weights", points, "limited the influences", [&](brep::BRep* mesh, const auto& free, const auto& locked) {
        return brep::weight::limit(*mesh, free, count, locked);
    });
}

/**
 **/
Change::Made prune(const Change::Subject& subject, const Points& points, float below) {
    return weigh(subject, "prune weights", points, "pruned the weights", [&](brep::BRep* mesh, const auto& free, const auto& locked) {
        return brep::weight::prune(*mesh, free, below, locked);
    });
}

/**
 **/
Change::Made smooth(const Change::Subject& subject, const Points& points, const std::string& group, float strength) {
    if (group.empty()) {
        return weigh(subject, "smooth weights", points, "smoothed the weights", [&](brep::BRep* mesh, const auto& free, const auto& locked) {
            return brep::weight::smooth(*mesh, free, std::nullopt, strength, locked);
        });
    }
    return weighGroup(subject, "smooth weights", points, group, [&](brep::BRep* mesh, brep::Index place, const auto& free, const auto& locked) {
        return brep::weight::smooth(*mesh, free, place, strength, locked);
    });
}

/**
 **/
Change::Made mirror(const Change::Subject& subject, const Points& points, const Mirroring& mirroring) {
    return ofFree(subject, "mirror weights", points, [&](const Points& free) {
        return Change::make(subject, "mirror weights", [&](brep::BRep* mesh) -> Said {
            const std::expected<brep::Index, v3d::type::Failure> from = subject.placeOf(*mesh, mirroring.from);
            if (!from) {
                return std::unexpected(from.error());
            }
            const std::string to = mirroring.to.empty() ? brep::weight::oppositeOf(mirroring.from).value_or("") : mirroring.to;
            if (to.empty()) {
                return v3d::type::fail("a group to mirror into is given when the name of the first, " + mirroring.from + ", has no left or right side");
            }
            const Places locked = places(subject, *mesh, free.locked);
            if (!locked) {
                return std::unexpected(locked.error());
            }
            std::optional<brep::Index> into = brep::weight::groupNamed(*mesh, to);
            if (!into) {
                const std::expected<brep::Index, v3d::type::Failure> added = brep::weight::addGroup(*mesh, to);
                if (!added) {
                    return std::unexpected(added.error());
                }
                into = *added;
            }
            return brep::weight::mirror(*mesh, free.points, *from, *into, mirroring.plane, *locked)
                .and_then([&](bool /*changed*/) { return complete(mesh, free, *locked, into); })
                .transform([&](bool /*changed*/) { return "mirrored the weights of " + subject.name() + " from " + mirroring.from + " into " + to; });
        });
    });
}

/**
 **/
Change::Made copyFrom(const Change::Subject& subject, const Points& points, const Change::Subject& from) {
    const std::expected<boost::shared_ptr<const brep::BRep>, v3d::type::Failure> source = from.geometry();
    if (!source) {
        return v3d::type::fail("copy weights: " + source.error().reason);
    }
    if (same(subject, from)) {
        return v3d::type::fail("copy weights: another mesh to copy from is given");
    }
    return weigh(subject, "copy weights", points, "copied the weights of " + from.name() + " to the points",
        [&](brep::BRep* mesh, const auto& free, const auto& locked) -> brep::Assigned {
            if ((*source)->groups().empty()) {
                return v3d::type::fail(from.name() + " has no weight groups");
            }
            const glm::mat4 world = from.world();
            const float volume = glm::determinant(glm::mat3(world));
            if (!std::isfinite(volume) || volume == 0.0F) {
                return v3d::type::fail(from.name() + " is scaled to nothing on an axis");
            }
            return brep::weight::transfer(*mesh, free, **source, glm::inverse(world) * subject.world(), locked);
        });
}

};  // namespace v3d::editor::command::weight
