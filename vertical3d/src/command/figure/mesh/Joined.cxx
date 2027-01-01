/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Joined.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Binds.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <set>
#include <utility>
#include <variant>
#include <vector>

#include "Seam.h"
#include "Seams.h"

#include <glm/mat3x3.hpp>

namespace v3d::editor::command::figure::mesh {

namespace flat = scene::item::flat;

/**
 **/
std::vector<std::int64_t> welded(const flat::Setup& setup, std::int64_t mesh) {
    std::set<std::int64_t> found{ mesh };
    for (std::size_t count = 0; count != found.size();) {
        count = found.size();
        for (const flat::Attachment& each : setup.attachments) {
            const auto* const taker = std::get_if<flat::Mesh>(&each.shape);
            if (taker == nullptr) {
                continue;
            }
            for (const flat::Mesh::Weld& weld : taker->welds) {
                if (found.contains(each.id) || found.contains(weld.source)) {
                    found.insert({ each.id, weld.source });
                }
            }
        }
    }
    std::vector<std::int64_t> ids;
    for (const flat::Attachment& each : setup.attachments) {
        if (found.contains(each.id)) {
            ids.push_back(each.id);
        }
    }
    return ids;
}

/**
 **/
std::vector<Joined> joined(const flat::Setup& setup, std::int64_t mesh) {
    std::map<std::int64_t, std::vector<Seam>> seams;
    // the mesh of each weld that holds points, and its source with what takes the points there
    std::vector<std::pair<std::int64_t, Joined>> welds;
    const std::vector<std::int64_t> all = welded(setup, mesh);
    for (const std::int64_t id : all) {
        flat::Mesh sewn = std::get<flat::Mesh>(setup.attachment(id)->shape);
        if (sewn.welds.empty()) {
            continue;
        }
        const std::expected<std::vector<Seam>, v3d::type::Failure> own = sew(setup, &sewn);
        if (!own) {
            continue;
        }
        seams[id] = *own;
        for (const Seam& seam : *own) {
            // the weld may have bound the mesh to the joint they have in common
            const auto to = toSource(sewn, std::get<flat::Mesh>(setup.attachment(seam.source)->shape));
            if (!seam.held.empty() && to) {
                welds.emplace_back(id, Joined{ .attachment = seam.source, .to = *to });
            }
        }
    }
    std::map<std::int64_t, glm::mat3> placed{ { mesh, glm::mat3(1.0F) } };
    for (std::size_t count = 0; count != placed.size();) {
        count = placed.size();
        for (const auto& [mine, source] : welds) {
            if (const auto taker = placed.find(mine); taker != placed.end()) {
                placed.try_emplace(source.attachment, taker->second * flat::undone(source.to));
            } else if (const auto other = placed.find(source.attachment); other != placed.end()) {
                placed.try_emplace(mine, other->second * source.to);
            }
        }
    }
    std::vector<Joined> made;
    for (const std::int64_t id : all) {
        if (const auto place = placed.find(id); place != placed.end()) {
            made.push_back({ .attachment = id, .to = place->second, .seams = std::move(seams[id]) });
        }
    }
    return made;
}

};  // namespace v3d::editor::command::figure::mesh
