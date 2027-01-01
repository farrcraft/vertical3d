/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "AttachmentRows.h"

#include <api/brep/BRep.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Edit.h>
#include <vertical3d/src/command/figure/mesh/Outlining.h>
#include <vertical3d/src/command/figure/mesh/Seams.h>
#include <vertical3d/src/command/figure/mesh/Weld.h>
#include <vertical3d/src/command/figure/Named.h>
#include <vertical3d/src/command/figure/Outlines.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/command/image/Change.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/control/figure/Record.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/BoundingBox.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "Parts.h"
#include "Widgets.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::figure::properties {

namespace {

namespace flat = scene::item::flat;
using Placing = command::figure::Placing;
using Subject = command::figure::Change::Subject;

/**
 * A region or a point placed another way.
 **/
std::optional<LiveChange::Step> placed(const Subject& subject, const Placing& placing) {
    return LiveChange::stepOf(subject, command::figure::placeRegion(subject, placing));
}

};  // namespace

/**
 **/
AttachmentRows::AttachmentRows(const Parts& parts) :
    parts_(parts),
    edits_(parts.document, parts.report) {
}

/**
 **/
void AttachmentRows::draw(v3d::ui::Immediate* ui, const boost::shared_ptr<flat::Figure>& figure, const flat::Attachment& attachment) {
    const std::string record = "attachment " + std::to_string(attachment.id);
    const flat::Slot* const slot = figure->setup().slot(attachment.slot);
    if (slot == nullptr) {
        return;
    }
    const Subject subject{ .scene = parts_.document->scene(), .figure = figure, .slot = slot->name, .region = attachment.name };
    if (const std::optional<std::string> named = name_.draw(ui, "Name", { .id = record, .name = attachment.name })) {
        parts_.live->finish();
        edits_.rename(figure, { .kind = Record::Kind::Attachment, .id = attachment.id, .name = attachment.name, .slot = attachment.slot }, *named);
        // what is drawn under the old name has no record to change
        return;
    }
    const Widgets widgets(ui, parts_.live, record);
    // a row can put another attachment in place of this one, so what the last rows read is a copy
    const std::int64_t id = attachment.id;
    const auto* const shown = std::get_if<flat::Mesh>(&attachment.shape);
    const std::optional<flat::Mesh> held = shown == nullptr ? std::nullopt : std::optional(*shown);
    std::visit([&](const auto& each) {
        shape(widgets, subject, each);
        if constexpr (requires { each.colour; }) {
            widgets.colour(each.colour, [&subject](const glm::vec4& value) { return LiveChange::stepOf(subject, command::figure::colourRegion(subject, value)); });
        }
    }, attachment.shape);
    if (!attachment.images().empty()) {
        images(ui, widgets, subject, attachment);
    }
    if (std::holds_alternative<flat::Region>(attachment.shape) || std::holds_alternative<flat::Mesh>(attachment.shape)) {
        trace(ui, widgets, subject);
    }
    if (held) {
        welds(ui, widgets, subject, id, *held);
    }
}

/**
 **/
template <typename Shape>
void AttachmentRows::place(const Widgets& widgets, const Subject& subject, const Shape& shape) const {
    widgets.pair("Translation", shape.translation, Widgets::distance(scene::symbol(subject.scene->length())),
        [&subject](const glm::vec2& value) { return placed(subject, { .translation = value }); });
    widgets.number("Angle", shape.rotation, Widgets::angle(), [&subject](float value) { return placed(subject, { .rotation = value }); });
}

/**
 **/
void AttachmentRows::shape(const Widgets& widgets, const Subject& subject, const flat::Region& region) const {
    place(widgets, subject, region);
    widgets.pair("Scale", region.scale, Widgets::plain(), [&subject](const glm::vec2& value) { return placed(subject, { .scale = value }); });
    widgets.pair("Size", region.size, Widgets::distance(scene::symbol(subject.scene->length())),
        [&subject](const glm::vec2& value) { return placed(subject, { .size = value }); });
}

/**
 **/
void AttachmentRows::shape(const Widgets& widgets, const Subject& subject, const flat::Mesh& mesh) const {
    widgets.says("Points " + std::to_string(mesh.geometry->vertexCount()));
    if (const std::optional<bool> stays = widgets.flag("Image Stays", parts_.meshes->imageStays)) {
        parts_.meshes->imageStays = *stays;
    }
    // the first of the list is what to do, and each of the others a slot to do it in
    std::vector<std::string> names{ "Choose a Slot" };
    for (const flat::Slot& slot : subject.figure->setup().slots) {
        names.push_back(slot.name);
    }
    if (const std::optional<std::size_t> picked = widgets.choice("Link Mesh To", 0, names)) {
        parts_.report(parts_.document->linkMesh(subject, { .slot = names[*picked] }, {}));
    }
}

/**
 **/
void AttachmentRows::welds(v3d::ui::Immediate* ui, const Widgets& widgets, const Subject& subject, std::int64_t id, const flat::Mesh& mesh) const {
    namespace figure = command::figure;
    const flat::Setup& setup = subject.figure->setup();
    const auto named = [&subject](const flat::Attachment& each) {
        const Subject found = figure::mesh::subjectOf(subject.scene, subject.figure, each);
        return figure::Named{ .slot = found.slot, .region = found.region, .skin = found.skin };
    };
    ui->pushId("welds");
    for (const flat::Mesh::Weld& weld : mesh.welds) {
        const flat::Attachment& source = *setup.attachment(weld.source);
        const figure::Named from = named(source);
        ui->pushId(static_cast<int>(weld.source));
        widgets.says("Welded to " + figure::mesh::inSlot(setup, source));
        // a drag is followed by the weld's own record, since each weld of the mesh has a distance
        const Widgets own(ui, parts_.live, "weld " + std::to_string(id) + " " + std::to_string(weld.source));
        Widgets::Look look = Widgets::distance(scene::symbol(subject.scene->length()));
        look.speed = WELD_DRAG;
        own.number("Distance", weld.distance, look,
            [&](float value) { return LiveChange::stepOf(subject, figure::mesh::weld(subject, from, std::max(value, 0.0F))); });
        const bool taken = ui->button("Unweld");
        ui->popId();
        if (taken) {
            parts_.live->finish();
            parts_.report(parts_.document->figure(figure::mesh::unweld(subject, from)));
            // what is left of the list is of the mesh from before
            break;
        }
    }
    ui->popId();
    // the first of the list is what to do, and each of the others a mesh to do it with
    std::vector<std::string> names{ "Choose a Mesh" };
    std::vector<figure::Named> meshes(1);
    for (const flat::Attachment& each : setup.attachments) {
        const auto* const other = std::get_if<flat::Mesh>(&each.shape);
        if (other != nullptr && each.id != id && std::ranges::find(mesh.welds, each.id, &flat::Mesh::Weld::source) == mesh.welds.end()) {
            names.push_back(figure::mesh::inSlot(setup, each));
            meshes.push_back(named(each));
        }
    }
    if (meshes.size() == 1) {
        return;
    }
    if (const std::optional<std::size_t> picked = widgets.choice("Weld To", 0, names); picked && *picked > 0) {
        parts_.report(parts_.document->figure(figure::mesh::weld(subject, meshes[*picked], std::nullopt)));
    }
}

/**
 **/
void AttachmentRows::shape(const Widgets& widgets, const Subject& subject, const flat::LinkedMesh& linked) {
    const flat::Attachment* const source = subject.figure->setup().attachment(linked.source);
    widgets.says("Shape of " + (source == nullptr ? std::string() : source->name));
}

/**
 **/
void AttachmentRows::shape(const Widgets& widgets, const Subject& subject, const flat::outline::Clipping& clip) const {
    std::vector<std::string> names{ "Front of the figure" };
    std::size_t chosen = 0;
    for (const flat::Slot& slot : subject.figure->setup().slots) {
        if (slot.name != subject.slot) {
            chosen = slot.id == clip.end ? names.size() : chosen;
            names.push_back(slot.name);
        }
    }
    if (const std::optional<std::size_t> picked = widgets.choice("Ends At", chosen, names)) {
        parts_.report(parts_.document->figure(command::figure::endClip(subject, { .slot = *picked == 0 ? std::string() : names[*picked] })));
    }
    if (widgets.choice("Keeps", clip.outside ? 1 : 0, { "Inside", "Outside" })) {
        parts_.report(parts_.document->figure(command::figure::endClip(subject, { .outside = !clip.outside })));
    }
}

/**
 **/
void AttachmentRows::shape(const Widgets& widgets, const Subject& /*subject*/, const flat::outline::BoundingBox& box) {
    widgets.says("Points " + std::to_string(box.geometry->vertexCount()));
}

/**
 **/
void AttachmentRows::shape(const Widgets& widgets, const Subject& subject, const flat::outline::Point& point) const {
    place(widgets, subject, point);
}

/**
 **/
void AttachmentRows::shape(const Widgets& widgets, const Subject& subject, const flat::outline::Path& path) const {
    if (const std::optional<bool> closed = widgets.flag("Closed", path.curve.closed)) {
        parts_.report(parts_.document->figure(command::figure::changePath(subject, { .closed = closed })));
    }
    if (const std::optional<bool> constant = widgets.flag("Constant Speed", path.constantSpeed)) {
        parts_.report(parts_.document->figure(command::figure::changePath(subject, { .constantSpeed = constant })));
    }
}

/**
 **/
void AttachmentRows::layer(const Widgets& widgets, const Subject& subject, const scene::image::File& file, std::int64_t part) const {
    const scene::image::Part& own = *std::ranges::find(file.parts, part, &scene::image::Part::id);
    if (!own.layer) {
        return;
    }
    const auto called = [](const scene::image::Part& each) {
        const std::string name = each.layer.value_or(scene::image::Layer()).name;
        return name + (name == each.name ? "" : " (" + each.name + ")");
    };
    const bool missing = own.layer->missing;
    // the first is what the part has, and the last of a part with a layer lets the layer go
    std::vector<std::string> names{ missing ? "Missing" : called(own) };
    std::vector<std::string> from{ own.name };
    for (const scene::image::Part& each : file.parts) {
        if (each.layer && !each.layer->missing && each.id != own.id) {
            names.push_back(called(each));
            from.push_back(each.name);
        }
    }
    if (!missing) {
        names.emplace_back("Not This Part");
    }
    if (missing) {
        widgets.says("The painted file has no layer " + own.layer->name);
    }
    const command::image::Change::Subject image{ .scene = subject.scene, .project = parts_.document->project(), .image = file.name, .part = own.name };
    if (const std::optional<std::size_t> picked = widgets.choice("Layer", 0, names)) {
        parts_.report(*picked < from.size() ? parts_.document->matchLayer(image, from[*picked]) : parts_.document->splitLayer(image));
    }
}

/**
 **/
void AttachmentRows::images(v3d::ui::Immediate* ui, const Widgets& widgets, const Subject& subject, const flat::Attachment& attachment) const {
    ui->text("Images");
    ui->pushId("images");
    const std::vector<std::int64_t>& parts = attachment.images();
    boost::shared_ptr<const scene::image::File> shown;
    for (std::size_t index = 0; index < parts.size(); index++) {
        const boost::shared_ptr<const scene::image::File> file = subject.scene->imageOf(parts[index]);
        if (!file) {
            continue;
        }
        const bool own = index == attachment.shown();
        if (own) {
            shown = file;
        }
        ui->pushId(static_cast<int>(index));
        const scene::image::Part& part = *std::ranges::find(file->parts, parts[index], &scene::image::Part::id);
        const bool missing = part.layer && part.layer->missing;
        const bool picked = ui->selectable(part.name + (missing ? " (missing)" : ""), own);
        ui->popId();
        if (picked && !own) {
            parts_.live->finish();
            parts_.report(parts_.document->showImages(subject, { .shown = index }));
        }
    }
    if (shown) {
        layer(widgets, subject, *shown, parts[attachment.shown()]);
        ui->textDisabled(shown->path);
        ui->textDisabled(std::to_string(shown->size.x) + " x " + std::to_string(shown->size.y) + " pixels");
        widgets.number("Pixels per Unit", shown->pixelsPerUnit, { .speed = 1.0F }, [&](float value) {
            return LiveChange::stepOf(subject, command::figure::scaleImages(subject, parts_.document->project(), shown->name, value));
        });
    }
    const bool painted = shown && std::ranges::any_of(shown->parts, [](const scene::image::Part& each) { return each.layer.has_value(); });
    if (painted && ui->button("Read Again")) {
        parts_.live->finish();
        parts_.report(parts_.document->readAgain({ .scene = subject.scene, .project = parts_.document->project(), .image = shown->name }));
    }
    if (parts_.run && ui->button("Choose Images")) {
        parts_.live->finish();
        parts_.run("region::choose_images");
    }
    if (std::holds_alternative<flat::Region>(attachment.shape) && ui->button("Take Image Size")) {
        parts_.live->finish();
        parts_.report(parts_.document->showImages(subject, { .resize = true }));
    }
    ui->popId();
}

/**
 **/
void AttachmentRows::trace(v3d::ui::Immediate* ui, const Widgets& widgets, const Subject& subject) const {
    command::figure::mesh::Outlining& tracing = parts_.meshes->tracing;
    ui->text("Trace");
    ui->pushId("trace");
    if (float threshold = tracing.outline.threshold; ui->sliderFloat("Threshold", &threshold, 0.0F, 1.0F)) {
        tracing.outline.threshold = threshold;
    }
    if (float tolerance = tracing.outline.tolerance; ui->dragFloat("Tolerance", &tolerance, Widgets::Look::FINE)) {
        tracing.outline.tolerance = std::max(tolerance, 0.0F);
    }
    ui->dragInt("Padding", &tracing.outline.padding, -MOST_PADDING, MOST_PADDING);
    if (int speck = static_cast<int>(tracing.outline.speck); ui->dragInt("Speck", &speck, 0, MOST_SPECK)) {
        tracing.outline.speck = static_cast<unsigned int>(speck);
    }
    if (const std::optional<bool> inside = widgets.flag("Points Inside", tracing.spacing.has_value())) {
        tracing.spacing = *inside ? std::optional(SPACING) : std::nullopt;
    }
    if (float spacing = tracing.spacing.value_or(SPACING); tracing.spacing && ui->dragFloat("Spacing", &spacing, Widgets::Look::FINE)) {
        tracing.spacing = std::max(spacing, Widgets::Look::FINE);
    }
    if (ui->button("Trace Image")) {
        parts_.live->finish();
        parts_.report(parts_.document->traceMesh(subject, tracing));
    }
    ui->popId();
}

};  // namespace v3d::editor::control::figure::properties
