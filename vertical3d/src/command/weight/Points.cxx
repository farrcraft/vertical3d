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
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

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
 * Change the weights of points, leaving some groups as they are.
 **/
using Weigh = std::function<brep::Assigned(brep::BRep* mesh, const std::vector<brep::Index>& locked)>;

/**
 * The same for one group, whose place is given.
 **/
using WeighGroup = std::function<brep::Assigned(brep::BRep* mesh, brep::Index group, const std::vector<brep::Index>& locked)>;

/**
 * The places of the groups that are locked, or why one is not a group.
 **/
Places places(const scene::item::Mesh& item, const std::vector<std::string>& groups) {
    std::vector<brep::Index> found;
    for (const std::string& group : groups) {
        const std::expected<brep::Index, v3d::type::Failure> place = Change::placeOf(item, group);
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
 * Make a change to any of the points' groups.
 * @param said what the change did, in words
 **/
Change::Made weigh(const Change::Subject& subject, const std::string& name, const Points& points, const std::string& said, const Weigh& edit) {
    return Change::make(subject, name, [&](brep::BRep* mesh) -> Said {
        return places(*subject.mesh, points.locked).and_then([&](const std::vector<brep::Index>& locked) {
            return edit(mesh, locked).and_then([&](bool /*changed*/) { return complete(mesh, points, locked, std::nullopt); });
        }).transform([&said, &subject](bool /*changed*/) { return said + " of " + subject.mesh->name(); });
    });
}

/**
 * Make a change to one of the points' groups.
 **/
Change::Made weighGroup(const Change::Subject& subject, const std::string& name, const Points& points, const std::string& group,
    const WeighGroup& edit) {
    return Change::make(subject, name, [&](brep::BRep* mesh) -> Said {
        const std::expected<brep::Index, v3d::type::Failure> place = Change::placeOf(*subject.mesh, group);
        if (!place) {
            return std::unexpected(place.error());
        }
        return places(*subject.mesh, points.locked).and_then([&](const std::vector<brep::Index>& locked) {
            return edit(mesh, *place, locked).and_then([&](bool /*changed*/) { return complete(mesh, points, locked, *place); });
        }).transform([&](bool /*changed*/) { return "changed the weights of " + subject.mesh->name() + " in " + group; });
    });
}

};  // namespace

/**
 **/
Change::Made set(const Change::Subject& subject, const Points& points, const std::string& group, float weight) {
    return weighGroup(subject, "set weights", points, group, [&](brep::BRep* mesh, brep::Index place, const std::vector<brep::Index>& locked) {
        return brep::weight::set(*mesh, points.points, place, weight, locked);
    });
}

/**
 **/
Change::Made add(const Change::Subject& subject, const Points& points, const std::string& group, float amount) {
    return weighGroup(subject, "add to weights", points, group, [&](brep::BRep* mesh, brep::Index place, const std::vector<brep::Index>& locked) {
        return brep::weight::add(*mesh, points.points, place, amount, locked);
    });
}

/**
 **/
Change::Made scale(const Change::Subject& subject, const Points& points, const std::string& group, float factor) {
    return weighGroup(subject, "scale weights", points, group, [&](brep::BRep* mesh, brep::Index place, const std::vector<brep::Index>& locked) {
        return brep::weight::scale(*mesh, points.points, place, factor, locked);
    });
}

/**
 **/
Change::Made normalize(const Change::Subject& subject, const Points& points) {
    return weigh(subject, "normalize weights", points, "normalized the weights", [&](brep::BRep* mesh, const std::vector<brep::Index>& locked) {
        return brep::weight::normalize(*mesh, points.points, locked);
    });
}

/**
 **/
Change::Made limit(const Change::Subject& subject, const Points& points, std::size_t count) {
    return weigh(subject, "limit weights", points, "limited the influences", [&](brep::BRep* mesh, const std::vector<brep::Index>& locked) {
        return brep::weight::limit(*mesh, points.points, count, locked);
    });
}

/**
 **/
Change::Made prune(const Change::Subject& subject, const Points& points, float below) {
    return weigh(subject, "prune weights", points, "pruned the weights", [&](brep::BRep* mesh, const std::vector<brep::Index>& locked) {
        return brep::weight::prune(*mesh, points.points, below, locked);
    });
}

/**
 **/
Change::Made smooth(const Change::Subject& subject, const Points& points, const std::string& group, float strength) {
    if (group.empty()) {
        return weigh(subject, "smooth weights", points, "smoothed the weights", [&](brep::BRep* mesh, const std::vector<brep::Index>& locked) {
            return brep::weight::smooth(*mesh, points.points, std::nullopt, strength, locked);
        });
    }
    return weighGroup(subject, "smooth weights", points, group, [&](brep::BRep* mesh, brep::Index place, const std::vector<brep::Index>& locked) {
        return brep::weight::smooth(*mesh, points.points, place, strength, locked);
    });
}

/**
 **/
Change::Made mirror(const Change::Subject& subject, const Points& points, const Mirroring& mirroring) {
    return Change::make(subject, "mirror weights", [&](brep::BRep* mesh) -> Said {
        const std::expected<brep::Index, v3d::type::Failure> from = Change::placeOf(*subject.mesh, mirroring.from);
        if (!from) {
            return std::unexpected(from.error());
        }
        const std::string to = mirroring.to.empty() ? brep::weight::oppositeOf(mirroring.from).value_or("") : mirroring.to;
        if (to.empty()) {
            return v3d::type::fail("a group to mirror into is given when the name of the first, " + mirroring.from + ", has no left or right side");
        }
        const Places locked = places(*subject.mesh, points.locked);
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
        return brep::weight::mirror(*mesh, points.points, *from, *into, mirroring.plane, *locked)
            .and_then([&](bool /*changed*/) { return complete(mesh, points, *locked, into); })
            .transform([&](bool /*changed*/) { return "mirrored the weights of " + subject.mesh->name() + " from " + mirroring.from + " into " + to; });
    });
}

/**
 **/
Change::Made copyFrom(const Change::Subject& subject, const Points& points, const boost::shared_ptr<scene::item::Mesh>& from) {
    if (!from || from == subject.mesh) {
        return v3d::type::fail("copy weights: another mesh to copy from is given");
    }
    return weigh(subject, "copy weights", points, "copied the weights of " + from->name() + " to the points",
        [&](brep::BRep* mesh, const std::vector<brep::Index>& locked) -> brep::Assigned {
            if (from->geometry()->groups().empty()) {
                return v3d::type::fail(from->name() + " has no weight groups");
            }
            const scene::evaluation::Evaluation shown = subject.scene->evaluate();
            const glm::mat4 source = shown.placed(from->id()).world;
            const float volume = glm::determinant(glm::mat3(source));
            if (!std::isfinite(volume) || volume == 0.0F) {
                return v3d::type::fail(from->name() + " is scaled to nothing on an axis");
            }
            return brep::weight::transfer(*mesh, points.points, *from->geometry(), glm::inverse(source) * shown.placed(subject.mesh->id()).world, locked);
        });
}

};  // namespace v3d::editor::command::weight
